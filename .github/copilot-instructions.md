# Working on abcdisk

## Build and validation

- From a fresh Git checkout, run `./autogen.sh && ./configure && make -j16`. Bootstrap requires Autoconf 2.71 or newer and Automake (including `aclocal`); use GNU Make 4.3 or newer. Edit `configure.ac`, `autoconf/m4/`, or `Makefile.in`, not the generated `configure`, `config/config.h`, or `Makefile`.
- The default build produces `abcwrite`, `abcread`, `deinter`, `abctext`, and `bin2abc`. It also builds `casencode` and `casdecode` when libsndfile is detected. Use `./configure --without-libsndfile` for a build without cassette tools, or `--with-libsndfile=DIR` for a nonstandard install.
- `make bin2abc` (`make bin2abc.exe` for a Windows host) builds the converter and its embedded loaders. `make asm` generates just the loader C/header pairs. To generate the loaders from a Git checkout, install Perl and put the GNU `z80-none-elf` binutils on `PATH` before running `./configure` (for example, `PATH=/opt/z80/bin:$PATH ./configure`). Release archives carry the generated C and headers, which `make clean` preserves.
- For C formatting, use `./Nindent -st path/to/file.c` to preview the preferred style without modifying the file. If the wrapper is absent, use `indent -npro -linux -i4 -nut -st path/to/file.c` (Linux style, four spaces, no tabs; ignores personal indent profiles).
- There is no automated test or lint target. For stricter compiler checks, configure with `--enable-werror` and rebuild from clean objects. As described in `README.txt`, run a tool with `--help` to see its command-line usage; some tools print usage and exit nonzero.

To run one disk-image smoke test, build just the reader and writer and round-trip one complete binary payload block:

```sh
(
    set -e
    make abcwrite abcread
    work=$(mktemp -d)
    trap '
        rm -f "$work/in/test.bin" "$work/out/test.bin" "$work/disk.img"
        rmdir "$work/in" "$work/out" "$work" 2>/dev/null || :
    ' EXIT
    mkdir -p "$work/in" "$work/out"
    { printf '\200\001\002\000'; dd if=/dev/zero bs=249 count=1 2>/dev/null; } > "$work/in/test.bin"
    ./abcwrite fd2 "$work/in" "$work/disk.img"
    ./abcread fd2 "$work/disk.img" "$work/out"
    cmp "$work/in/test.bin" "$work/out/test.bin"
)
```

## Architecture and format conventions

- **Disk images:** `abcwrite.c` builds ABC-DOS/UFD-DOS images from host directories; `abcread.c` lists or extracts them and can infer geometry with `auto`. `formats.c` defines named geometries, while `util.c:get_sector()` maps logical 256-byte sectors to physical image offsets, including interleave, track offset, and head/cylinder order. Use that helper rather than indexing `disk->image` directly for filesystem data. Allocation and extent fields use cluster numbers; `cluster_shift` converts these to logical sectors. `deinter` separately undoes software interleaving in a raw dump.
- **File payloads and cassette:** `abcfile.c:make_abcfile()` converts host input into 253-byte ABC payload blocks, without storage headers, and closes the input stream. The disk writer adds a three-byte per-sector header; `casencode.c` adds cassette framing and can modulate the stream into audio. `casdecode.c` recovers payload blocks from audio. Text payloads use CR line endings and ETX markers, and `abctext` converts the extracted blocks to host text. Binary extraction keeps padding, so compare whole 253-byte blocks or account for padding in round-trip tests.
- **Names:** Use `mangle_name()` and `unmangle_filename()` for space-padded, dotless ABC 8+3 names and the ABC-to-host character mapping. Use `embed_name()` for CR-padded loader strings such as chain targets; those are a different representation.
- **Program conversion:** `bin2abc.c` stages raw binaries or Intel HEX in a 64 KiB `struct bindata`. The `isset` map distinguishes unwritten addresses from explicit zero bytes. `relocs.c` handles relocation input and packing; the output backends produce ABS, BASIC source, or ABC80/ABC800 BAC files.
- **ELF BACs:** `elfread.c` reads a Z80 executable linked with `ld -q`; `elfbac.c` packs relocation streams for `asm/src/elfrun.inc` and `reloc2.asm`. Applications keep resident code and pristine `.data` in the file, copy/clear the writable area at HEAP on each RUN, and retain the previous bases for resident rebasing. Drivers install once and advance BOFA or BOTTOM. BASIC calls require preserving IY and the stack; ABC80 also passes `ERRCODE` in DE on entry.
- **Z80 loaders:** Edit `.asm` and `.inc` in `asm/src/`. Use `.asm` for unpreprocessed sources and `.s` for preprocessed output in `asm/build/`, not a case-only extension difference. GNU binutils links each loader at address zero; `asm/src/mkcsrc.pl` turns the flat binary and exported `.text` symbols into C arrays and `*_SYM_*` byte offsets in `asm/obj/`. Mark offsets used by `bac80.c` or `bac800.c` with `.globl`; do not treat ROM addresses or linker BSS symbols as file offsets.
- **Host portability:** `compiler.h` consumes the generated config header and centralizes compiler attributes and host-library fallbacks, including `clib/dirent` for hosts without `<dirent.h>`. Keep host configuration and on-disk encoding separate; `get16()` and `set16()` in `bin2abc.h` explicitly read and write little-endian bytes.
