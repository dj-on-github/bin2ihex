# bin2ihex

Converts a binary file to Intel HEX. The input is assumed to be loaded at
address 0.

## Build

```
make
```

## Usage

```
bin2ihex [-o outfile] [-l len] [infile]
```

* `infile` — binary input. If omitted (or given as `-`), input is read from stdin.
* `-o <file>` — write the hex output to `<file>` instead of stdout.
* `-l <len>` — data bytes per record, 1–255 (default 16).
* `-h` — usage.

Examples:

```
bin2ihex firmware.bin > firmware.hex
bin2ihex -o firmware.hex firmware.bin
cat firmware.bin | bin2ihex -l 32 -o firmware.hex
```

## Output format

Data goes out as type 00 records. Files larger than 64K are supported: when the
address crosses a 64K boundary an Extended Linear Address record (type 04) is
emitted to set the upper 16 address bits, giving a full 32 bit address space
(well beyond the 24 bits required). Files that fit in the first 64K produce no
type 04 records at all. A record never straddles a 64K boundary. The stream ends
with the type 01 end-of-file record.

Exit status is 0 on success, 1 on error.
