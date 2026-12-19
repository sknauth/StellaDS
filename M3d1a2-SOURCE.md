# StellaDS M3d.1a corrected hardware test candidate

`StellaDS-M3d1a2-quick-menu.nds` has SHA-256 `c1871e36ce6f099317e95bb84df07807364918b93a4e48ac6091e984ed6c50ad`. This binary corrects Quick Menu flicker and protects touch input during Macro LCD swaps. The hardware follow-up is pending. The [milestone report](https://github.com/sknauth/ndsi-macro/blob/main/docs/emulators/stellads-m3d1a.md#focused-hardware-regression) includes the acceptance checklist.

## Corresponding source and build

- [StellaDS source at `38843795e68d6c8fdc3b9ea741baaf11dc18ff2c`](https://github.com/sknauth/StellaDS/tree/38843795e68d6c8fdc3b9ea741baaf11dc18ff2c), the implementation revision merged into this test-build branch. It includes the changed frontend, original assets, ARM7 source and Makefiles. The upstream base is `f8883d341727971e49e7ac4be88f5817d5b8236a`.
- [libmacro source at `6366bd0a675cb13fc91126edf98cce46a620e54d`](https://github.com/sknauth/ndsi-macro/tree/6366bd0a675cb13fc91126edf98cce46a620e54d/libmacro). This revision removes redundant Quick Menu presentations. It carries the existing MIT notices.

From sibling clones named `StellaDS` and `ndsi-macro`, run the following in their parent directory. Use the clean output in `build_root`.

```bash
build_root=$(mktemp -d)
mkdir "$build_root/source" "$build_root/library"
git -C StellaDS archive 38843795e68d6c8fdc3b9ea741baaf11dc18ff2c | tar -xf - -C "$build_root/source"
git -C ndsi-macro archive 6366bd0a675cb13fc91126edf98cce46a620e54d libmacro | tar -xf - -C "$build_root/library"
docker run --rm --network none \
  --user "$(id -u):$(id -g)" -e HOME=/tmp -e SOURCE_DATE_EPOCH=1797707058 \
  -v "$build_root/source:/src" -v "$build_root/library/libmacro:/libmacro:ro" -w /src \
  devkitpro/devkitarm@sha256:a998edf6b06416b5c053edbcd879abfa22b1b88e9cd3f267f5c4ee9fec71a93a \
  sh -c 'make clean && make -j1 LIBMACRO_DIR=/libmacro'
sha256sum "$build_root/source/StellaDS.nds"
```

The epoch pins the embedded build date to the corrected StellaDS source commit. The image contains devkitARM r65-1 with GCC 14.2.0, libnds 1.8.3-1, libfat-nds 1.1.5-1, dswifi 0.4.2-1, devkitARM CRT and rules, grit 0.9.2-1 and ndstool 2.3.1-1.

## Notices and SDK source

The combined StellaDS executable is distributed under the applicable GPL version 2 terms. StellaDS and Stella retain their existing copyright and attribution, including credits to wavemotion-dave, Alekmaul, The Chuckster, and the Stella Team and the separate Aaron Giles notice. [GPL version 2](LICENSE) · [Copyright and third-party notice](Copyright.txt) · [Upstream credits](README.md)

**This binary uses Ron Fries's TIA Chip Sound Simulator**, copyright 1996–1997 Ron Fries, under the [GNU Library General Public License version 2](M3d1a-notices/LGPL-2.0.txt). The complete corresponding implementation and its original notices are in [TIASound.cpp](arm9/source/emucore/TIASound.cpp) and [TIASound.hxx](arm9/source/emucore/TIASound.hxx). The source checkouts and build command above supply the application source and relink procedure. To relink with your modifications to TIA Sound, edit those files under `build_root/source` before invoking the same Docker build. You may modify the work for your own use and reverse engineer it to debug those modifications under section 6.

libmacro is copyright 2026 Steffen Knauth and is available separately under [MIT](M3d1a-notices/libmacro-MIT.txt). The bundled tiny `printf` preserves [Marco Paland's MIT notice](M3d1a-notices/printf-MIT.txt) and corresponding [source](arm9/source/printf.c). Preserve both notices when redistributing the combined program.

| Component | Exact upstream source | Applicable notice |
| --- | --- | --- |
| libnds 1.8.3 | [`04ff07cd2ac0f3f0c13adc7d54fd2c5b850341d8`](https://github.com/devkitPro/libnds/tree/04ff07cd2ac0f3f0c13adc7d54fd2c5b850341d8) | [libnds license](M3d1a-notices/libnds_license.txt) and individual source notices |
| libfat-nds 1.1.5 | [`fef8efe371e97b5b2281c6a8f6e4ba6c46f7dd12`](https://github.com/devkitPro/libfat/tree/fef8efe371e97b5b2281c6a8f6e4ba6c46f7dd12) | [libfat BSD notice](M3d1a-notices/libfat-notice.txt) |
| dswifi 0.4.2 | [`3b4faeacaee5c3d47037f6862df8735516795e86`](https://github.com/devkitPro/dswifi/tree/3b4faeacaee5c3d47037f6862df8735516795e86) | [dswifi MIT notice](M3d1a-notices/dswifi_license.txt) |
| devkitARM DS startup and linker inputs | [devkitarm-crtls 1.2.6 `9788af74f0f3cfd903cffdc903d514fc073a0f95`](https://github.com/devkitPro/devkitarm-crtls/tree/9788af74f0f3cfd903cffdc903d514fc073a0f95) | The unchanged DS CRT source is available under [MPL 2.0](M3d1a-notices/MPL-2.0.txt). See the linked source for individual notices. |
| devkitARM build rules | [devkitarm-rules 1.5.1 `ab0f5c46edaf0d3e7d582bf0e66430dbde92a902`](https://github.com/devkitPro/devkitarm-rules/tree/ab0f5c46edaf0d3e7d582bf0e66430dbde92a902) | Build-time rules |
| devkitARM r65 compiler and runtime inputs | [devkitARM r65 build scripts and patches `72ca8f813fded3d456b67132a0a8433c4a1fee80`](https://github.com/devkitPro/buildscripts/tree/72ca8f813fded3d456b67132a0a8433c4a1fee80/dkarm-eabi) · [GCC 14.2.0](https://gcc.gnu.org/pub/gcc/releases/gcc-14.2.0/) · [newlib 4.4.0.20231231](https://sourceware.org/pub/newlib/newlib-4.4.0.20231231.tar.gz) | [GCC Runtime Library Exception](https://www.gnu.org/licenses/gcc-exception-3.1.html) · [newlib notices](M3d1a-notices/COPYING.NEWLIB) |
