# Phase 4 : Guide de Validation Build et Qualite

## Prerequis

Machine cible : Debian stable 32-bit avec 3DFX Voodoo 5 5500 AGP.

### Paquets requis

```bash
sudo apt update
sudo apt install build-essential linux-headers-$(uname -r) \
    sparse cppcheck perl
```

### Verification du kernel

Le driver necessite `CONFIG_DRM_LEGACY=y`. Verifier :

```bash
# Methode 1: fichier config
grep CONFIG_DRM_LEGACY /boot/config-$(uname -r)

# Methode 2: /proc
zcat /proc/config.gz 2>/dev/null | grep CONFIG_DRM_LEGACY

# Resultat attendu: CONFIG_DRM_LEGACY=y
```

**Kernels supportes** : 5.4 a 5.18 (les APIs `drm_legacy_*` ont ete supprimees en 6.2).

---

## Etape 1 : Compilation

### Build automatique (script)

```bash
cd /chemin/vers/tdfx_driver
./tests/validate_build.sh
```

Le script effectue automatiquement les etapes 1-7 ci-dessous et produit un rapport dans `results/build_validation/`.

### Build manuel

```bash
cd /chemin/vers/tdfx_driver
make clean
make
```

**Resultat attendu** : zero erreurs, zero warnings, fichier `tdfx.ko` genere.

Verification :

```bash
ls -la tdfx.ko
modinfo tdfx.ko
```

Le `modinfo` doit montrer :
- `license: GPL v2`
- `description: 3dfx Banshee/Voodoo3/Voodoo5`
- `parm: enable_sli:Enable SLI on dual VSA-100 cards (bool)`
- Au moins 6 alias PCI (121a:0003, 121a:0004, 121a:0005, 121a:0007, 121a:0009, 121a:000b)

---

## Etape 2 : checkpatch.pl

```bash
# Depuis le repertoire du driver
KDIR=/lib/modules/$(uname -r)/build

$KDIR/scripts/checkpatch.pl --no-tree -f tdfx_drv.c
$KDIR/scripts/checkpatch.pl --no-tree -f tdfx_drv.h
$KDIR/scripts/checkpatch.pl --no-tree -f tdfx_regs.h
$KDIR/scripts/checkpatch.pl --no-tree -f tdfx_sli.c
```

**Objectif** : zero erreurs. Les warnings sont acceptables s'ils sont justifies.

### Warnings connus et acceptes

| Warning | Raison |
|---------|--------|
| `SPDX_LICENSE_TAG` | Le tag est present, forme acceptable |
| `LONG_LINE` | Certaines lignes de defines registres depassent 80 chars |

---

## Etape 3 : Analyse statique sparse

```bash
make clean
make C=2
```

sparse detecte :
- Annotations `__iomem` manquantes
- Problemes d'endianness
- Violations de contexte de lock

**Objectif** : zero erreurs, minimum de warnings.

---

## Etape 4 : cppcheck

```bash
cppcheck --enable=warning,style,performance \
    --suppress=missingIncludeSystem \
    --quiet \
    tdfx_drv.c tdfx_sli.c tdfx_drv.h tdfx_regs.h
```

**Objectif** : zero issues critiques.

---

## Etape 5 : Verification des symboles

```bash
# Lister les symboles globaux
nm tdfx.ko | grep " T "

# Verifier les symboles SLI
nm tdfx.ko | grep -i sli
```

**Attendu** :
- `tdfx_detect_chips`, `tdfx_sli_enable`, `tdfx_sli_disable` visibles (appeles depuis tdfx_drv.c)
- `tdfx_map_chip`, `tdfx_detect_chip_type` doivent etre `static` (symboles `t` minuscule)
- `init_module`, `cleanup_module` presents (fonctions module standard)

---

## Etape 6 : Validation module sur hardware

### Prerequis hardware

```bash
# Verifier la presence du hardware
lspci -nn | grep 121a

# Resultat attendu pour Voodoo 5 5500 :
# xx:xx.0 VGA compatible controller [0300]: 3dfx Interactive, Inc. [121a:0009]
# xx:xx.1 VGA compatible controller [0300]: 3dfx Interactive, Inc. [121a:0009]
```

Les **deux fonctions PCI** (xx:xx.0 et xx:xx.1) doivent etre visibles.

### Blacklister le module in-tree

```bash
echo "blacklist tdfx" | sudo tee /etc/modprobe.d/tdfx-blacklist.conf
sudo rmmod tdfx 2>/dev/null || true
```

### Test automatique (script)

```bash
sudo ./tests/validate_module.sh
```

### Test manuel

```bash
# Charger avec SLI active
sudo insmod tdfx.ko enable_sli=1
dmesg | grep -i tdfx

# Verifier les messages attendus :
#   "chip 0: MMIO at ..."
#   "chip 1: MMIO at ..."
#   "dual VSA-100 detected (Voodoo 5 5500)"
#   "SLI enabled: 16-line interleave, 2 chips"

# Verifier le device DRM
ls -la /dev/dri/card0

# Dechargement
sudo rmmod tdfx
dmesg | grep -i tdfx
# Verifier "SLI disabled"

# Test sans SLI
sudo insmod tdfx.ko enable_sli=0
dmesg | grep -i tdfx
# Verifier "SLI disabled by module parameter"
sudo rmmod tdfx
```

---

## Etape 7 : Compatibilite kernel

Tester la compilation sur au moins 2 versions de kernel :

| Kernel | Statut attendu |
|--------|---------------|
| 5.10.x (Debian 11) | Compile sans erreur |
| 5.15.x (cible) | Compile sans erreur |
| 6.1.x (Debian 12) | Peut echouer (drm_legacy_* supprime) |

Pour tester avec un autre kernel sans redemarrer :

```bash
# Installer les headers d'un autre kernel
sudo apt install linux-headers-5.10.0-xx-686

# Compiler pour ce kernel
make clean
make KVER=5.10.0-xx-686
```

---

## Checklist finale

| # | Verification | Status |
|---|-------------|--------|
| 1 | `make` sans erreurs ni warnings | [ ] |
| 2 | `modinfo` montre licence GPL, param enable_sli, 6 alias PCI | [ ] |
| 3 | `checkpatch.pl` zero erreurs sur les 4 fichiers | [ ] |
| 4 | `sparse` (C=2) zero erreurs | [ ] |
| 5 | `cppcheck` zero issues critiques | [ ] |
| 6 | Symboles : fonctions internes sont `static` | [ ] |
| 7 | `insmod` charge sans erreur, dmesg OK | [ ] |
| 8 | Dual VSA-100 detecte, SLI active | [ ] |
| 9 | `rmmod` dechargement propre | [ ] |
| 10 | `enable_sli=0` desactive correctement le SLI | [ ] |

---

## Problemes connus

### Erreur : "Unknown symbol drm_legacy_pci_init"
Le kernel n'a pas `CONFIG_DRM_LEGACY=y`. Il faut recompiler le kernel ou utiliser un kernel plus ancien.

### Erreur : "module verification failed: signature"
Secure Boot est active. Desactiver dans le BIOS ou signer le module :
```bash
sudo /usr/src/linux-headers-$(uname -r)/scripts/sign-file \
    sha256 /path/to/MOK.priv /path/to/MOK.der tdfx.ko
```

### Warning : "tdfx: module license 'GPL v2' taints kernel"
Normal pour un module out-of-tree. Sans consequence.
