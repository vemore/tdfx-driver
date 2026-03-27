# Specification: Dual VSA-100 Support for the Linux tdfx Driver

## Background

[3DFX](https://en.wikipedia.org/wiki/3dfx) is a company who designed graphical cards with 3D hardware acceleration. The [3DFX Voodoo 5 5500](https://en.wikipedia.org/wiki/Voodoo_5) is the last and most powerful 3D card developed and sold by 3DFX. The latest 3DFX graphics cards, including the Voodoo 5 5500, use the [VSA-100 chip](https://theretroweb.com/chips/3962) for 3D rendering. The main 3D API available is [Glide](https://en.wikipedia.org/wiki/Glide_(API)), which has been released later as Open Source.

[Nvidia acquired 3DFX's intellectual property](https://www.cnet.com/culture/nvidia-completes-3dfx-buyout), and stopped providing technical support for 3DFX products. At the time of this acquisition, hardware and software [technical documents](https://3dfx.retropc.se/reference.html) have been released by 3DFX.

The Linux kernel includes [tdfx](https://linux.die.net/man/4/tdfx), an Xorg driver which supports different Voodoo cards, including the 3DFX Voodoo 3, Voodoo 4 and Voodoo 5 models. The [Wine](https://www.winehq.org) project provides the Windows API to Linux, and allows to run Windows 3D applications and games.

### Related projects

- Multiple [hardware projects](https://www.clubic.com/actualite-529014-ans-apres-sa-sortie-la-carte-3dfx-voodoo-4-integree-a-un-ordinateur-portable.html) related to 3DFX hardware are in progress.
- The [ReactOS](https://reactos.org) operating system is an Open Source alternative to Windows, and provides compatibility with the Windows drivers model. ReactOS now [supports 3DFX Voodoo 5 cards](https://www.tomshardware.com/pc-components/gpus/reactos-now-supports-3dfxs-voodoo5-gpus-open-source-windows-alternative-offers-near-native-performance-for-retro-gamers).
- The [BeOS](https://discuss.haiku-os.org/t/beos-5-0-opengl-acceleration-and-unreal-tournament/13195) operating system also supports 3DFX graphical cards.
- The [3DFX Voodoo 5 6000](https://www.techpowerup.com/gpu-specs/voodoo5-6000.c3536) is a prototype hardware designed with four VSA-100. Very few [Voodoo 5 6000 have been built](http://www.x86-secret.com/articles/divers/v5-6000/v56kfr-6.htm).

## Hardware specificities

The 3DFX Voodoo 5 5500 hardware is similar to the 3DFX Voodoo 4 4500, with a major difference. In order to improve the performances, the hardware of the Voodoo 5 5500 has been designed with two VSA-100 components, instead of only one VSA-100. Each VSA-100 has its own local memory. Both VSA-100 can work in parallel to perform 3D operations. The VSA-100 components must be explicitly programmed by the device driver to achieve higher performances.

## Limitation

The Linux tdfx Xorg driver only supports one VSA-100 component. The tdfx driver lacks the code required to use both VSA-100 components. The two VSA-100 must be used in parallel, with code synchronisation primitives, in order to double the 3D processing output capabilities. The tdfx driver is efficient on 3DFX Voodoo 3 or Voodoo 4 boards, but is not efficient on Voodoo 5 5500 boards.

## Functional requirements

| ID | Requirement |
|----|-------------|
| F1 | The Linux tdfx driver shall be extended to support both VSA-100 components present, instead of only one VSA-100. |
| F2 | The API of the modified tdfx driver shall be identical to the API of the original tdfx driver. |
| F3 | No change shall be required in the 3D applications and libraries. |
| F4 | The overhead of the management of two VSA-100 instead of one VSA-100 must be as low as possible, without breaking the compatibility and the security of the tdfx device driver. |
| F5 | The maximum expected improvement of performances is 100%. |

## Testing requirements

Testing must be done with a comparison of the results obtained by the initial tdfx driver, and by the results obtained by the modified tdfx driver.

| ID | Level | Description |
|----|-------|-------------|
| T1 | Simple | Execution of Xorg 3D test tools: `glxinfo` and `glxgears`. |
| T2 | Functional | Execution one by one of all 3D primitives from the Glide API, with a measurement of the number of primitives that can be executed during a period of time. |
| T3 | Extended | Execution one by one of all 3D primitives from Glide, from the OpenGL standard with Mesa, and from DirectX. Tests must be performed from a Linux application and from a Windows application running through Wine. It is normal that some 3D primitives cannot be executed on 3DFX hardware, because the hardware lacks T&L (Transform & Lighting) and other recent hardware features. For the primitives not implemented, the driver or the library shall not crash, but shall return an error that indicates clearly the origin of the limitation (i.e. not implemented, impossible to implement because of hardware limitations). |
| T4 | Performance (Linux) | Execution of a Linux native OpenGL benchmark. |
| T5 | Performance (Windows) | Execution of a Windows DirectX benchmark on Linux with Wine. |

## Testing environment

- Testing on emulated hardware with a hardware emulation tool like MAME is possible, but is complex.
- Testing is expected to be done on **real hardware**, on a 32-bit PC with a real 3DFX Voodoo 5 5500 AGP card.
- Testing environment shall use **Debian stable**, with a version of Debian as recent as possible, a kernel as recent as possible, and a version of Xorg as recent as possible.
- The testing environment must support a version as recent as possible of the unmodified tdfx driver.
- The tdfx driver must be built as an **external kernel module** for testing.
