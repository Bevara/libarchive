# libarchive
This filter opens comic book archives in RAR (.cbr) and 7z (.cb7) and outputs
their first page as it is stored, for the decoder of its picture format (JPEG,
PNG, WebP, GIF...).

## What it does, and what it leaves to other filters

The filter lists the pictures of the archive, extracts the one whose name comes
first - numbers compared as numbers, so that `page9` comes before `page10`,
hidden files and `__MACOSX` left out - and hands it over unchanged. A page
therefore names the decoders its pictures need:

```html
<img is="universal-img_1" src="book.cbr" using="mm_solver_minimal_1.0.1"
     with="libarchive_1;libjpeg_1;libpng_1;libwebp_1">
```

The format of a picture is read from its first bytes, not from its name: JPEG,
PNG, WebP, GIF, TIFF, JPEG 2000, BMP, AVIF, HEIF, JPEG XL, JPEG XR and QOI are
recognised.
The first six were tried with their decoders.

Two libraries read the archives, each where the other falls short:

| Archive | Library |
|---|---|
| RAR up to version 4, solid archives included | [unarr](https://github.com/selmf/unarr) 1.2.1 |
| RAR 5; 7z (LZMA, LZMA2, PPMd, bzip2, deflate); ZIP and TAR files named .cbr | [libarchive](https://libarchive.org/) 3.8.11 |

unarr does not read RAR 5; libarchive stops at the second file of a solid RAR 4
archive. No code comes from RAR or UnRAR.

`unarr.patch` corrects unarr, which kept the repeated low bits of a distance
from one table of codes to the next.

## Limits

- **The first page only.**
- Archives protected by a password are refused, and so are those in several
  volumes, 7z archives compressed with Zstandard, self-extracting archives and
  ACE archives (.cba).
- A first page that is cut short or fails its checksum is refused, rather than
  replaced by the next one.
- The compression of RAR 2.x goes through unarr, but no such file was at hand
  to check it.
- `.cbz` and `.cbt` files are read by `libmupdf`.

## Verification

| Checked | Against | Result |
|---|---|---|
| the page extracted, 4 files from `test_signals/tools/gen_comic_samples.py` | the picture archived | identical, byte for byte |
| RAR 4 test archives of libarchive, one volume | unarr and libarchive | the 24 files both extract are identical |
| RAR 5 and 7z test archives of libarchive | their own checksums | read, except those that are damaged, encrypted, in several volumes, in Zstandard or compressed twice with LZMA2 |
| 480,000 damaged archives, natively | AddressSanitizer, UndefinedBehaviorSanitizer | no fault, at most 0.02 s each |

## Requirements

[CMake](https://cmake.org/) is used as a build system. To install it, follow
[Debian build instructions](developing_in_debian.md).

[Emscripten SDK](https://emscripten.org/) is required for building
WebAssembly artifacts. To install it, follow the
[Download and Install](https://emscripten.org/docs/getting_started/downloads.html)
guide:

```bash
cd $OPT

# Get the emsdk repo.
git clone https://github.com/emscripten-core/emsdk.git

# Enter that directory.
cd emsdk

# Download and install the latest SDK tools.
./emsdk install latest

# Make the "latest" SDK "active" for the current user. (writes ~/.emscripten file)
./emsdk activate latest
```

## Building the accessor

```bash
# Setup EMSDK and other environment variables. In practice EMSDK is set to be
# $OPT/emsdk.
source $OPT/emsdk/emsdk_env.sh

# Assuming you are in the root level of the cloned repo :
emcmake cmake .
emmake make
```

Once built, you can use and distribute libarchive_1.wasm with your universal tags.

## Documentation

For more details, please visit our documentation at https://bevara.com/documentation/develop/.
