# Zip archives

Written by `tests/tools/archives/hostile_archives.py --out tests/fixtures/zip`; change the script, never an archive.
Each holds a complete package `arm`, except where the archive cannot be read at all or holds no entry.

- `hostile/`: one entry is refused, and with it the archive. The file's name says why.
- `damaged/`: `wrong_checksum`, `corrupt_deflate`, `ends_early` and `zip64_zero_stored` open, and their
  `arm/materials/textures/wood.png`, which no document names, is damaged; every other entry is sound. In
  `holds_more_than_declared` that file declares 10 bytes and holds 5,000. `truncated`, `not_a_zip`, `empty_file` and
  `bytes_before` do not open.
- `accepted/`: odd archives that are sound.
