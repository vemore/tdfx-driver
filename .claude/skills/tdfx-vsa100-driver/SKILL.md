---
name: tdfx-vsa100-driver
description: Expert knowledge for extending the Linux tdfx driver to support dual VSA-100 chips on 3DFX Voodoo 5 5500. Triggers on "tdfx", "VSA-100", "Voodoo 5", "SLI", "dual chip", "3DFX driver", "scanline interleave".
---

# tdfx Dual VSA-100 Driver Development

Expert knowledge for extending the Linux tdfx kernel driver to leverage both VSA-100 chips on the 3DFX Voodoo 5 5500.

## VSA-100 Chip Architecture

### Overview
- The VSA-100 is the 3D rendering chip in Voodoo 4/5 cards
- Each VSA-100 has its own dedicated local framebuffer memory (typically 32MB per chip on the V5 5500)
- The Voodoo 5 5500 has **two** VSA-100 chips; the V5 6000 prototype had four
- No hardware T&L (Transform & Lighting) — all geometry processing is done in software/driver
- Register access via MMIO (memory-mapped I/O)
- Chips use **SLI (Scan Line Interleave)** for parallel rendering

### VSA-100 Key Registers (MMIO offsets)

| Register         | Offset   | Description                          |
|------------------|----------|--------------------------------------|
| `status`         | 0x000    | Chip status and FIFO state           |
| `intrCtrl`       | 0x004    | Interrupt control                    |
| `vRetrace`       | 0x008    | Vertical retrace counter             |
| `cmdFifoBase`    | 0x1e0    | Command FIFO base address            |
| `cmdFifoBump`    | 0x1e8    | Command FIFO write bump              |
| `cmdFifoRdPtr`   | 0x1e4    | Command FIFO read pointer            |
| `cmdFifoDepth`   | 0x1ec    | Command FIFO depth                   |
| `cmdFifoHoles`   | 0x1f0    | Command FIFO holes count             |
| `sliCtrl`        | 0x200    | SLI configuration register           |
| `sliAACtrl`      | 0x204    | SLI anti-aliasing control            |
| `miscInit0`      | 0x210    | Miscellaneous init register 0        |
| `miscInit1`      | 0x214    | Miscellaneous init register 1        |

### SLI Modes

The VSA-100 supports several SLI rendering modes:

1. **Scanline Interleave (primary)**: Each chip renders alternate scanlines
   - Chip 0 (master): even scanlines (0, 2, 4, ...)
   - Chip 1 (slave): odd scanlines (1, 3, 5, ...)
2. **AA SLI**: Each chip renders full frame at offset, combined for anti-aliasing
3. **Disabled**: Only master chip renders (current tdfx driver behavior)

## Dual-Chip Detection and Initialization

### PCI Enumeration

Both VSA-100 chips appear as separate PCI devices. The driver must:
1. Enumerate both PCI functions
2. Map MMIO regions for both chips
3. Establish master/slave relationship

```c
/*
 * Detect and initialize both VSA-100 chips.
 * The master chip is the primary PCI function.
 * The slave chip is the secondary PCI function on the same card.
 */
struct tdfx_chip {
	void __iomem *mmio_base;
	resource_size_t mmio_start;
	resource_size_t mmio_len;
	u32 chip_id;		/* 0 = master, 1 = slave */
	u32 *cmd_fifo;		/* command FIFO virtual address */
	dma_addr_t cmd_fifo_dma;
	u32 cmd_fifo_size;
};

struct tdfx_device {
	struct pci_dev *pdev;
	struct tdfx_chip chip[2];
	int num_chips;		/* 1 for Voodoo 4, 2 for Voodoo 5 5500 */
	bool sli_enabled;
	spinlock_t sli_lock;	/* protects SLI state transitions */
};

static int tdfx_detect_chips(struct tdfx_device *tdfx)
{
	struct pci_dev *pdev = tdfx->pdev;
	int i;

	/* Map primary (master) chip */
	tdfx->chip[0].mmio_start = pci_resource_start(pdev, 0);
	tdfx->chip[0].mmio_len = pci_resource_len(pdev, 0);
	tdfx->chip[0].mmio_base = devm_ioremap(&pdev->dev,
		tdfx->chip[0].mmio_start, tdfx->chip[0].mmio_len);
	if (!tdfx->chip[0].mmio_base)
		return -ENOMEM;
	tdfx->chip[0].chip_id = 0;
	tdfx->num_chips = 1;

	/*
	 * Check for secondary (slave) VSA-100.
	 * On Voodoo 5 5500, the slave is at BAR 2 or is a
	 * separate PCI function sharing the same bus/slot.
	 */
	if (pci_resource_len(pdev, 2) > 0) {
		tdfx->chip[1].mmio_start = pci_resource_start(pdev, 2);
		tdfx->chip[1].mmio_len = pci_resource_len(pdev, 2);
		tdfx->chip[1].mmio_base = devm_ioremap(&pdev->dev,
			tdfx->chip[1].mmio_start,
			tdfx->chip[1].mmio_len);
		if (!tdfx->chip[1].mmio_base)
			return -ENOMEM;
		tdfx->chip[1].chip_id = 1;
		tdfx->num_chips = 2;
		dev_info(&pdev->dev,
			 "Dual VSA-100 detected (Voodoo 5 5500)\n");
	}

	return 0;
}
```

## SLI Configuration

### Enabling Scanline Interleave

```c
/* SLI control register bits */
#define TDFX_SLI_ENABLE		BIT(0)
#define TDFX_SLI_MASTER		BIT(1)
#define TDFX_SLI_SLAVE		BIT(2)
#define TDFX_SLI_RENDERMASK	GENMASK(5, 4)
#define TDFX_SLI_SCANLINE	(0x0 << 4)	/* scanline interleave */
#define TDFX_SLI_AA		(0x1 << 4)	/* AA mode */

#define TDFX_REG_SLI_CTRL	0x200
#define TDFX_REG_SLI_AA_CTRL	0x204

static void tdfx_chip_write(struct tdfx_chip *chip, u32 reg, u32 val)
{
	writel(val, chip->mmio_base + reg);
}

static u32 tdfx_chip_read(struct tdfx_chip *chip, u32 reg)
{
	return readl(chip->mmio_base + reg);
}

static int tdfx_sli_enable(struct tdfx_device *tdfx)
{
	unsigned long flags;

	if (tdfx->num_chips < 2)
		return -ENODEV;

	spin_lock_irqsave(&tdfx->sli_lock, flags);

	/* Configure master chip */
	tdfx_chip_write(&tdfx->chip[0], TDFX_REG_SLI_CTRL,
			TDFX_SLI_ENABLE | TDFX_SLI_MASTER |
			TDFX_SLI_SCANLINE);

	/* Configure slave chip */
	tdfx_chip_write(&tdfx->chip[1], TDFX_REG_SLI_CTRL,
			TDFX_SLI_ENABLE | TDFX_SLI_SLAVE |
			TDFX_SLI_SCANLINE);

	tdfx->sli_enabled = true;

	spin_unlock_irqrestore(&tdfx->sli_lock, flags);

	dev_info(&tdfx->pdev->dev,
		 "SLI scanline interleave enabled\n");
	return 0;
}
```

## Command FIFO Management

Each VSA-100 has its own command FIFO. In SLI mode, identical commands must be submitted to both FIFOs for state consistency, while rendering commands are dispatched to the appropriate chip based on scanline ownership.

```c
#define TDFX_REG_CMD_FIFO_BASE		0x1e0
#define TDFX_REG_CMD_FIFO_RDPTR	0x1e4
#define TDFX_REG_CMD_FIFO_BUMP		0x1e8
#define TDFX_REG_CMD_FIFO_DEPTH	0x1ec

#define TDFX_FIFO_TIMEOUT_US		10000

/*
 * Wait for FIFO space on a single chip.
 * Returns 0 on success, -ETIMEDOUT if FIFO is full.
 */
static int tdfx_fifo_wait(struct tdfx_chip *chip, u32 entries)
{
	u32 depth;
	int timeout = TDFX_FIFO_TIMEOUT_US;

	while (timeout > 0) {
		depth = tdfx_chip_read(chip, TDFX_REG_CMD_FIFO_DEPTH);
		if (depth >= entries)
			return 0;
		udelay(1);
		timeout--;
	}

	return -ETIMEDOUT;
}

/*
 * Submit a command to both chips (broadcast mode).
 * Used for state-setting commands that must be consistent.
 */
static int tdfx_sli_broadcast_cmd(struct tdfx_device *tdfx,
				   u32 reg, u32 val)
{
	int i, ret;

	for (i = 0; i < tdfx->num_chips; i++) {
		ret = tdfx_fifo_wait(&tdfx->chip[i], 1);
		if (ret)
			return ret;
		tdfx_chip_write(&tdfx->chip[i], reg, val);
	}

	return 0;
}
```

## Synchronization Primitives

### Frame Synchronization

Both chips must complete their scanlines before a buffer swap.

```c
#define TDFX_REG_STATUS		0x000
#define TDFX_STATUS_BUSY	BIT(9)
#define TDFX_REG_VRETRACE	0x008

/*
 * Wait for both chips to reach vertical retrace.
 * This ensures both chips have finished rendering their
 * respective scanlines before swapping buffers.
 */
static int tdfx_sli_sync_vretrace(struct tdfx_device *tdfx)
{
	int i, timeout;

	for (i = 0; i < tdfx->num_chips; i++) {
		timeout = 100000; /* ~100ms at 1us per loop */
		while (timeout > 0) {
			u32 status = tdfx_chip_read(&tdfx->chip[i],
						    TDFX_REG_STATUS);
			if (!(status & TDFX_STATUS_BUSY))
				break;
			udelay(1);
			timeout--;
		}
		if (timeout == 0) {
			dev_warn(&tdfx->pdev->dev,
				 "VSA-100 chip %d sync timeout\n", i);
			return -ETIMEDOUT;
		}
	}

	return 0;
}
```

### Buffer Swap Synchronization

```c
/*
 * Perform synchronized buffer swap on both chips.
 * Both chips must finish rendering before the swap,
 * and the swap must happen atomically.
 */
static int tdfx_sli_swap_buffers(struct tdfx_device *tdfx)
{
	unsigned long flags;
	int ret;

	spin_lock_irqsave(&tdfx->sli_lock, flags);

	/* Wait for both chips to finish */
	ret = tdfx_sli_sync_vretrace(tdfx);
	if (ret)
		goto out;

	/* Issue swap command to both chips simultaneously */
	ret = tdfx_sli_broadcast_cmd(tdfx, TDFX_REG_SWAP_BUFFER, 0);

out:
	spin_unlock_irqrestore(&tdfx->sli_lock, flags);
	return ret;
}
```

## Image Compositing

In SLI scanline interleave mode, the final image is composed by the DAC (RAMDAC) which reads alternating scanlines from each chip's framebuffer. The master chip's DAC performs the compositing in hardware:

- Even scanlines: read from master's local framebuffer
- Odd scanlines: read from slave's local framebuffer via inter-chip bus

No software compositing is needed in scanline interleave mode — this is handled by the VSA-100 hardware.

## Design Principles

1. **API compatibility**: The modified driver exposes the same IOCTL interface. Applications and Mesa/Glide libraries see no difference.
2. **Transparent SLI**: SLI is enabled internally by the driver when two chips are detected. No user configuration required.
3. **Minimal overhead**: Use hardware compositing (DAC-level SLI), not software blitting.
4. **Graceful fallback**: If the slave chip fails or is absent, fall back to single-chip mode silently.
5. **No crash on unsupported ops**: Return `-ENOSYS` or `-EOPNOTSUPP` with `dev_dbg()` message for unsupported hardware features (T&L, shaders, etc.).
6. **Spinlock, not mutex**: SLI synchronization is in the rendering hot path — use spinlocks for minimal latency.

## Key Technical References

- 3DFX technical documents: https://3dfx.retropc.se/reference.html
- VSA-100 chip specs: https://theretroweb.com/chips/3962
- Glide API (open source): https://en.wikipedia.org/wiki/Glide_(API)
- Linux tdfx driver man page: https://linux.die.net/man/4/tdfx
- Voodoo 5 5500 specs: https://en.wikipedia.org/wiki/Voodoo_5
