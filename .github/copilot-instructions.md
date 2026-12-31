# Working on abcdisk

## Build and validation

- From a fresh Git checkout, build in the source tree with `./autogen.sh && ./configure && make -j16`. Bootstrap requires Autoconf 2.71 or newer and Automake (including `aclocal`). Edit `configure.ac`, `autoconf/m4/`, or `Makefile.in`, not the generated `configure`, `config/config.h`, or `Makefile`.
- The default build produces `abcwrite`, `abcread`, `deinter`, and `abctext`. It also builds `casencode` and `casdecode` when libsndfile is detected. Use `./configure --without-libsndfile` for a build without cassette tools, or `--with-libsndfile=DIR` for a nonstandard install.
- `bin2abc` is an explicit target, not part of `make` or `make install`. From a clean checkout, run `make asmsrc` before `make bin2abc` to generate all loader headers. This requires Perl and the **z88dk** `z80asm`; use `./configure --with-z88dk=DIR` to set the assembler search directory. If `bin2abc.c` fails on the undefined `no_return` annotation, `make --eval='bin2abc.o: CPPFLAGS += -Dno_return=_Noreturn\ void' bin2abc` is a temporary workaround with a C11-capable compiler.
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
- **Program conversion:** `bin2abc.c` stages raw binaries or Intel HEX in a 64 KiB `struct bindata`. The `isset` map distinguishes unwritten addresses from explicit zero bytes. `relocs.c` handles relocation input and packing; the output backends produce ABS, BASIC source, or ABC80/ABC800 BAC files. For BAC loaders, edit the `.asm`/`.inc` sources: z88dk produces `.bin`/`.map` files, then `asmsrc/mkcsrc.pl` generates the C byte arrays and `*_SYM_*` offsets that `bac80.c` and `bac800.c` use to patch the loaders.
- **Host portability:** `compiler.h` consumes the generated config header and centralizes compiler attributes and host-library fallbacks, including `clib/dirent` for hosts without `<dirent.h>`. Keep host configuration and on-disk encoding separate; `get16()` and `set16()` in `bin2abc.h` explicitly read and write little-endian bytes.
