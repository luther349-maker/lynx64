# Lynx Parser Port, Forms, Optimizations and Memory Map

This document records the investigation into porting real Lynx parser code
to the Commodore 64, the trimmed implementation now linked into Lynx64,
the GET-form support built on top of it, the rendering fast paths, the
measured memory footprint, and the Lynx features intentionally left out of
the C64 build.

## Source snapshot

The vendored tree in `third_party/lynx` is the Lynx development tree
(README identifies Lynx 2.9.3, May 2026). The parser-related sources are:

| File | Lines | Role |
| --- | ---: | --- |
| `WWW/Library/Implementation/HTMLDTD.c` | 335 | HTML DTD tables (`tags_table0`/`tags_table1`, entity table) |
| `WWW/Library/Implementation/SGML.c` | 5,168 | SGML tokenizer/parser and DTD-driven tree/stack handling |
| `src/HTML.c` | 8,101 | Lynx HTML stream handler (converts SGML events to GridText) |
| `src/GridText.c` | large | Screen/line layout, links, forms, attributes |
| `src/LYCurses.c`, `src/LYCurses.h` | large | Curses UI layer and many shared declarations |

`SGML.c` itself is tied to the wider Lynx build: `HTUtils.h`, `HTAccess.h`,
`HTChunk.h`, `UCAux.h`, `LYCharSets.h`, `LYGlobalDefs.h`, `LYStrings.h`,
`LYUtils.h`, and `LYStructs.h`/`LYCurses.h`. Several of those headers pull
in POSIX sockets, stdio, time, and curses types even when the parser only
needs a small subset.

## Investigation results

### `HTMLDTD.c` spike

With a minimal stub include directory, the unmodified `HTMLDTD.c`
compiled for `c64` at `-Oirs`, but `od65` measured:

| Segment | Size (bytes) |
| --- | ---: |
| CODE | 1,033 |
| RODATA | 12,281 |
| BSS | 3,225 |
| DATA | 249 |
| **Total footprint** | **16,788** |

Most of that was generated old/new DTD tables, including 32-bit tag-class
masks, attributes/events, and Unicode/chartrans data, emitted before any
of `SGML.c` was added.

### `SGML.c` spike

Compiling unmodified `SGML.c` initially produced 40 errors from missing
Lynx configuration, curses leakage through shared headers, `malloc`/
`calloc`/`free` declarations, and missing character constants. Resolving
the compatibility surface exposed larger problems for a stock C64:

- unmodified `SGML.c` compiled with cc65 `-Oirs` measured ~45.4 KB of CODE
  (about 45,369 bytes) and ~32.6 KB of CODE at `-O`;
- most of that is CJK/EUC/SJIS conversion, Unicode/chartrans handling,
  pretty-source/trace output, `SELECT`/`OBJECT` alternate paths, dynamic
  `HTChunk`/heap use, marked-section includes and recovery buffers;
- the complete Phase A image had only ~7.5 KB free before the reserved
  stack, and its own renderer still needed to remain.

A literal "compile all of Lynx unchanged" approach therefore does not fit
in a stock 64 KB C64 alongside the VIC-II screen at `$0400`, I/O at
`$D000`, and the reserved stack.

## Trimmed implementation

### `src/lynx/SGML.c`

Derived from Lynx's `WWW/Library/Implementation/SGML.c`, preserving the
real state-machine/DTD parser structure in a compact C64 form:

- DTD-driven `SGMLFindTag()` binary search over a sorted tag table, with
  inlined PETSCII case folding in `case_comp()`;
- `HTStream` parser stream with `SGML_new()`, character/string/write
  entry points and free/abort cleanup;
- `HTStructured` target callbacks (`put_character`, `put_string`,
  `put_block`, `start_element`, `end_element`, `put_entity`);
- states for text, start tags, end tags, tag gaps, attribute names and
  values, single/double-quoted values, named entities, decimal/hex
  numeric entities, comments, doctype/internal subsets, processing
  instructions, junk tags and literal elements;
- element stack with Lynx-style validity/auto-close checks for omitted
  end tags (`p`, `li`, `td`, `th`, `tr`, heading/list/table/block
  recovery), unmatched/misnested end-tag recovery, whitespace-tolerant
  literal close-tag matching, and end-of-input stack unwinding;
- literal handling for `script`/`style`/`xmp`/`listing`, plus EOF
  flushing of unterminated literal, tag/end-tag and entity buffers;
- fixed static storage only: a 12-entry element stack plus one overflow
  slot when full, 95-byte tag/attribute/entity buffer, three retained
  attribute values, and no heap allocation.

Fast paths accelerate ordinary markup without changing parser behavior:

- `SGML_write()` scans contiguous printable text into `put_block()`
  calls and only drops into the character state machine for markup,
  entities and controls;
- `fast_tag()` handles attribute-free start/end tags directly, including
  top-of-stack matching for end tags and a one-entry tag-name lookup
  cache;
- `fast_attrs()` parses ordinary whitespace-separated attributes with
  quoted or unquoted values directly into the same attribute slots;
- any unusual syntax, literal context or tag split across input chunks
  returns to the full state machine from the original input position.

Removed from the C64 parser copy:

- CJK/Japanese/Chinese/Korean EUC/SJIS/JIS/GBK/Big5/UTF-8 conversion and
  `S_in_kanji` paths;
- Unicode/chartrans tables, character-set translation, CP1252 handling
  and Unicode replacement logic;
- `USE_PRETTYSRC`, trace/debug logging and associated strings;
- `SELECT`/`OBJECT` alternate parsing, form-only state and marked
  sections/includes;
- cookie/CSI recovery hacks and dynamic `HTChunk`/heap-backed parser
  state;
- recover buffers and alternative DTD generations.

The C64 copy keeps the parser behavior needed by the browser rather than
Lynx's curses/GridText front end.

### `src/lynx/HTMLDTD.c`

Generated/trimmed from Lynx's `HTMLDTD.c` and DTD tables into one sorted
table of 93 HTML elements plus the compact content-model classes/flags
used by the parser. Attribute data is limited to the browser's needs:

- `a`: `href`
- `form`: `action`, `method`
- `input`: `name`, `type`, `value`

All other attributes are parsed but ignored. `img` is recognized as an
empty element with no image attributes retained. Entity helpers
`HTMLEntityText()` and `HTMLEntityNumeric()` replace the full Lynx
entity/Unicode tables with 26 common named entities and numeric ASCII
plus selected Latin-1/punctuation approximations.

### `src/lynx_compat/`

Minimal cc65-compatible headers (`HTUtils.h`, `HTStream.h`, `HTChunk.h`,
`SGML.h`, `HTMLDTD.h`, `hdr_HTMLDTD.h`) provide the types, callback
structures and fixed-buffer chunks needed by the trimmed parser. They
avoid pulling in Lynx's curses, network, file-cache and Unicode headers.

### `src/html.c` and GET forms

The 40-column renderer implements the `HTStructured` target interface
directly:

- parser `start_element`/`end_element` callbacks map element numbers to
  title, heading, paragraph, list, pre, table, block, link, form-control
  and page-break formatting;
- parser text/entity callbacks feed the existing PETSCII wrapping,
  indentation, `pend_space`, and page-full logic;
- `a href` values are decoded for named entities and decimal/hex numeric
  references and resolved through the existing URL/history layer;
- a new `a` start tag auto-closes an open anchor (misnested/nested link
  recovery), and the renderer tracks anchor nesting defensively;
- `script`/`style` literal text is suppressed by the target and
  `select`/`option` text is suppressed while inside a select;
- `<img>` is accepted as an empty element and ignored (no alt text and
  no image decoding).

Form and control support stored in `src/page.c`:

- `<form action method>` creates a form action URL (resolved against the
  page URL) and a form index; `method="post"` sets `FORM_POST`, which
  submission rejects with `POST forms not supported`.
- `<input>` is recognized as `text`/`search`/`email`/`url`/`tel`/
  `number` (or missing/unknown text defaults), `hidden`, or `submit`.
  Hidden inputs are stored as `FIELD_HIDDEN` fields; text inputs become
  `FIELD_TEXT` fields plus `CTRL_TEXT` controls and render inline as
  `[value padded to 24 columns]` before flushing to their own line;
  submit inputs become `CTRL_SUBMIT` controls rendered as `[label]`.
- `SPACE` cycles all controls in page order: links, text boxes and submit
  buttons. `RETURN` opens a link, edits and submits a text box, or
  submits a submit button.
- The text editor uses the message row with `DEL`/backspace erase and
  `RUN/STOP` cancel; `RETURN` saves the value, updates the stored page
  line/column field position and submits the containing form.
- GET submission URL-encodes field names and values (including hidden
  fields), appends `?`/`&` correctly to an existing query string, rejects
  `POST`, and reuses the normal navigation/history path.

### Page continuation and loading progress

The fixed `Page` buffer still holds at most `MAX_PAGE_LINES` (128) rendered
lines, but continuation uses the existing fetch path without adding a
second page buffer:

- `N` re-fetches the current URL with a `skip_lines` count passed to
  `html_begin()`/`html_begin_plain()`.
- The streaming renderer counts every line it would emit, discards lines
  below the skip count (tracking blank-line state for paragraph layout),
  and then collects the next 128 lines into the normal `Page`.
- Controls, links, form fields and URLs are collected only for the
  displayed continuation page; status messages and scroll indicators add
  the page's starting line offset. `R` reloads at the same continuation
  offset, and `B` returns to the previous history URL from its first page.
- During body download, `read_body()` updates a compact 24-cell
  `Loading [####....]` bar on the message row and holds a short tail
  between receive chunks so a `NO CARRIER` result split across chunks is
  detected instead of rendered as page text.

### Optimizations

Rendering work was reduced without changing the page model or behavior:

- `target_text_block()` has a buffered fast path over printable PETSCII
  bytes, avoiding per-character callback overhead and redundant wrap
  checks while preserving space collapsing and heading case mapping.
- `page_add_line()` copies rows through direct row pointers instead of
  repeated 2D indexing/row multiplication; the screen draw loop also uses
  row pointers, and streaming paragraph breaks track blank lines in a
  one-byte renderer flag instead of rescanning the previous page row.
- `ui_scroll_content()` calls `screen_scroll_up()`/`screen_scroll_down()`
  in `src/scroll.s`, small 6502 routines that copy the 20x40 content rows
  of screen RAM and color RAM directly with absolute indexed addressing
  in 256-byte blocks. Only the newly exposed row is redrawn from the page
  buffer after each scroll.
- `html.c` tracks `cur_has_mark`; unmarked lines and blank break lines
  pass `marks == NULL` to `page_add_line()`, skipping the link-run scan
  entirely. Lines with no run marks store `marks[row].n = 0` without
  scanning.
- `SGML_write()`/`fast_tag()`/`fast_attrs()` avoid the character state
  machine for ordinary tags, attributes and text runs.
- Header parsing stores only needed values directly (`g_status`,
  `g_chunked`, `g_next`, `g_urlbuf`); the body reader reuses `g_urlbuf`
  as its 64-byte receive buffer and scans for `NO CARRIER` directly.
- Page URLs moved from a fixed `32 x 96` byte array (3,072 bytes) to a
  packed null-terminated arena (`URL_ARENA_SIZE` 1,664 bytes, `url_off[32]`
  offsets and `url_used`), accessed through `page_url()`. The 96-byte
  string limit and 32-URL cap remain.
- `PAGE_RUNS` is 4 compact linked-cell runs per rendered line; the `n`
  counter still records how many runs were stored.

### Build flags

`Makefile` compiles browser and parser sources with size-oriented cc65
`-O`, assembles the drivers with cc65, and links with
`-Wl '-D__STACKSIZE__=768'`. `-I src/lynx_compat` supplies the parser
headers. The `-O` choice and static buffers keep the linked image within
the stock 64 KB address space while leaving a small code-size margin.
`ca65`/`ld65` from the same vendored cc65 tree assemble and link the
Turbo Tape loader image for the TAP packaging target.

### Ultimate 64 / MOS 6551 ACIA build

`make ultimate` builds PRG-only `build/lynx64-u64.prg` (interactive) and
`build/lynx64-u64-auto.prg` (autostart) with `-DLYNX64_ACIA=1` and a
separate `build/u64/obj` tree. The UP9600 build excludes
`src/acia6551.s`; the Ultimate build excludes `src/up9600.s`, so the two
transport drivers never share memory or symbols. The Ultimate build is
fixed at 9600 baud, ignores `MODEM_BAUD`, and compiles out the startup
baud selector (`src/ui.c`, `src/main.c`) and `modem_set_baud`.

`src/acia6551.s` drives the Ultimate's built-in emulated MOS 6551 ACIA
at `$DE00` with the Modem Settings **ACIA (6551) Mapping** set to
**DE00/IRQ** (IRQ mapping only; no NMI mapping):

- Control register `$DE03 = $1E` selects 8 bits, 1 stop bit, no parity,
  internal clock, 9600 baud. Command `$09` enables DTR/TX and RX IRQ with
  RTS asserted; `$01` drops RTS/asserts RX pause; `$02` stops/resets the
  port.
- A KERNAL `$0314` IRQ handler reads `$DE01` status, drains `$DE00` while
  RX-full is set, and chains to the saved KERNAL handler via `jmp $EA31`.
  `acia_start` saves the vector and `acia_stop` restores it and resets
  the ACIA on quit.
- Received bytes enter a 256-byte ring buffer. The IRQ handler pauses RX
  with command `$01` at 192 buffered bytes; `acia_get` resumes with `$09`
  below 64 buffered bytes and re-asserts RTS before transmit. `acia_put`
  keeps each status/data RX check atomic (brief SEI) with the IRQ handler
  so a byte is neither duplicated nor lost between polling and IRQ.
- The U64 VHDL ACIA uses the standard 6551 rate table and clears status
  IRQ on status read; data read clears RX-full/errors. Both the U64 VHDL
  and VICE have a one-byte RX holding register without a FIFO, so the
  ring plus RTS pause is required to avoid overruns at 9600.

Hardware/VICE settings:

- Ultimate 64 Modem Settings: **ACIA (6551) Mapping** = `DE00/IRQ`,
  **Hardware Mode** = `SwiftLink` (default), **RTS Handshake (Rx)** =
  `Enabled` (must remain enabled so the RTS pause stops RX), and
  **Drop connection on DTR low** enabled. Other handshaking defaults are
  left intact.
- VICE: `-acia1 -acia1base 0xDE00 -acia1irq 2 -acia1mode 0 -myaciadev 0
  -rsdev1 <pty-or-device> -rsdev1baud 9600`. Mode 0 is VICE's Normal
  6551 rate table; SwiftLink mode 1 doubles rates and does not match the
  Ultimate VHDL ACIA.

### Disk and cassette packaging

`make dist` builds `build/lynx64.d64` and `build/lynx64.tap`:

- The D64 is created with `c1541` by `tools/mkd64.py` as a plain stock
  KERNAL disk containing `LYNX64` (interactive, first directory entry)
  and `LYNX64-AUTO` (compiled-in `START_URL`). Load one from BASIC with
  `LOAD"LYNX64",8,1` and `RUN` (or the `LYNX64-AUTO` filename for the
  autostart build).
- The TAP is generated by `tools/prg2tap.py` from `build/lynx64.prg` and
  the 178-byte loader image `build/taploader.bin` assembled from
  `tools/taploader.s` (linked for `$0200` with `tools/taploader.cfg`).
  It carries the primary `LYNX64` program only as a single turbo payload;
  `LYNX64-AUTO` remains on the D64.
- The first tape file uses standard KERNAL format with both copies of the
  header and data blocks: a 12-byte `10 SYS 2061` BASIC stub at `$0801`,
  a 16-byte relocator at `$080D` that copies the loader to `$0200`, and the
  loader bytes at `$081D`. The KERNAL loads this short bootstrap at normal
  tape speed; `RUN` enters the relocator and starts the loader at `$0200`.
- The loader switches on the cassette motor, blanks the display (`$D011 =
  $0B`) so VIC-II badline stalls cannot add jitter to pulse measurements,
  and measures pulse widths with CIA#2 timer A (`$DD04/$DD05`, threshold
  272 cycles via `$0110`). It synchronizes on the Turbo Tape pilot byte
  `$02`, expects the countdown `$09..$01` and block ID byte, reads the
  exclusive start/end address header (`$02` block), then reads the data
  block (`$00` block) MSB-first with no parity and verifies the trailing
  XOR checksum. Bits use 216-cycle `0` pulses (`0x1B` TAP units) and
  328-cycle `1` pulses (`0x29`); each block has 256 pilot bytes. On success
  it stops the timer, restores the display (`$D011 = $1B`) and normal
  memory map (`$01 = $37`), enables IRQs and jumps to `$080D`. A checksum
  failure flashes the border.

## Memory measurements

Current default UP9600 build map from `build/lynx64.map` /
`build/lynx64-auto.map` (4800-baud default, cc65 c64 target,
`__HIMEM__=$D000`, 768-byte stack at `$CD00-$CFFF`):

| Segment | Start–End | Size (bytes) |
| --- | --- | ---: |
| `EXEHDR` | `$0801-$080C` | 12 |
| `STARTUP` | `$080D-$083F` | 51 |
| `CODE` | `$0840-$901B` | 34,780 |
| `RODATA` | `$901C-$9ED0` | 3,765 |
| `DATA` | `$9ED1-$9F06` | 54 |
| `INIT` | `$9F07-$9F22` | 28 |
| `BSS` | `$9F23-$CCC6` | 11,684 |
| **Load image** | `$0801-$CCC6` | **50,374** |

The `.prg` file is 38,730 bytes (BSS is zero-initialized at run time).
BSS ends at `$CCC6`, leaving 58 bytes before the reserved stack at
`$CD00`. The 40x25 screen (`$0400`) and I/O area (`$D000-$DFFF`) are not
used for program data. Compiler stack and temporaries live in the 768-byte
`$CD00-$CFFF` stack region.

The Ultimate ACIA build map (`build/lynx64-u64.map` /
`build/lynx64-u64-auto.map`) drops the UP9600 driver, baud selector and
setbaud state and links `acia6551.o`:

| Segment | Start–End | Size (bytes) |
| --- | --- | ---: |
| `CODE` | `$0840-$8A9C` | 33,373 |
| `RODATA` | `$8A9D-$9855` | 3,513 |
| `DATA` | `$9856-$988A` | 53 |
| `INIT` | `$988B-$98A6` | 28 |
| `BSS` | `$98A7-$C5B3` | 11,533 |
| **Load image** | `$0801-$C5B3` | **48,563** |

Its `.prg` file is 37,070 bytes and BSS ends at `$C5B3`, leaving 1,869
bytes before the reserved `$CD00` stack region.

Parser and renderer object sizes measured with `od65 --dump-segments`:

| Object | CODE | RODATA | BSS | DATA |
| --- | ---: | ---: | ---: | ---: |
| `build/lynx/SGML.o` | 9,142 | 33 | 463 | 0 |
| `build/lynx/HTMLDTD.o` | 520 | 1,703 | 0 | 0 |
| `build/obj/html.o` | 6,174 | 92 | 359 | 0 |

Total parser code + tables + BSS is 11,861 bytes. `MAX_PAGE_LINES` is 128;
the line buffer, mark storage and packed URL arena account for the bulk
of the `Page` BSS.

## Supported and unsupported Lynx features

### Supported

- DTD lookup for 93 HTML elements (known and unknown tags).
- Start/end tags with mixed/uppercase names, whitespace, self-closing
  slash, double-quoted, single-quoted and unquoted attributes, boolean
  attributes and `>` inside quoted values.
- Common malformed-input recovery: unclosed elements, omitted `p`/`li`/
  `td`/`th`/`tr`/heading end tags, misnested inline/block tags, stray end
  tags, `<` not starting a valid tag, comments, doctype/internal subsets,
  processing instructions and unknown tags.
- Named entities and decimal/hex numeric entities in text and in
  attribute values (attribute references require their terminating `;`).
- Literal skipping of `script`/`style` bodies (including whitespace
  around literal close tags and a full element stack), EOF flushing of
  unterminated literal/tag/entity text; `pre`/`xmp`/`listing`
  preformatted rendering.
- Link extraction for `a href` with relative/root-relative/query/
  fragment/absolute HTTP URLs.
- GET forms with `form action,method`, hidden inputs, text-like inputs,
  submit buttons, inline control editing, and URL-encoded submission.

### Not supported / omitted

- Full Lynx UI/GridText/curses, POST/form encoding types other than GET
  URL encoding, cookies, authentication, CSS, JavaScript execution,
  frames and `base href`.
- Image loading/decoding or `img` rendering; `<img>` is an ignored empty
  element and `alt` is not displayed.
- Character-set selection, Unicode/UTF-8 output, CJK/EUC/SJIS/Big5
  conversion, CP1252, and the full Lynx entity/chartrans tables.
  Unsupported raw bytes that are not printable PETSCII are dropped;
  unknown named/numeric entities are emitted literally (or survive as
  text characters where printable).
- Pretty-source, trace/debug, file cache, marked-section includes,
  `SELECT`/`OPTION`/`OBJECT` alternate parsing, and heap-backed parser
  buffers.
- HTTPS/TLS, HTTP chunked responses, POST submission and other protocols.
- HTML tags outside the compact DTD are treated as unknown tags; tags
  outside the renderer's supported list are parsed without styling.
- Arbitrarily deep nesting: the static parser stack is bounded at 12
  levels plus one overflow tag; parser tags/attributes/entities are
  bounded at 95 bytes.

## Validation

- `make clean && make autostart && make` succeeds with the parser objects
  linked into `build/lynx64-auto.prg` and `build/lynx64.prg`; `make dist`
  also builds `build/lynx64.d64` and the fast-loader `build/lynx64.tap`.
- The plain D64 has been loaded under VICE with a true 1541 emulation
  using the stock KERNAL (`LOAD"LYNX64",8,1` then `RUN`) to reach the
  browser's modem baud selection screen and built-in home page.
- The TAP image has been loaded under VICE from its KERNAL bootstrap,
  through the Turbo Tape loader/checksum path, to the browser's modem baud
  selection screen.
- The Lynx-derived parser has been exercised against real-world markup:
  uppercase and unclosed tags, omitted list/table end tags, comments,
  doctype with an internal subset, processing instructions,
  script/style skipping with whitespace close tags and full-stack script
  overflow, quoted/unquoted/single-quoted attributes, `>` inside quoted
  attribute values, named/numeric entities in text and `href`,
  nested/misnested anchor recovery, self-closing `br`, ignored `img`, and
  EOF stack cleanup.
- The UP9600 browser flow has been verified under VICE at 300, 1200, 2400,
  4800 and 9600 baud with matching startup-screen selection (4800 remains
  the default and recommended rate; 9600 is selectable but more sensitive
  to C64 receive-timing/interrupt latency): startup, navigation,
  history, reload, redirects, HTTP errors, plain text, long-page
  truncation/scrolling (including fast screen/color-RAM scrolling), GET
  form editing/submission (including hidden fields and URL encoding),
  built-in home page and quit. Default 4800 RETURN-only startup plus
  navigation, 9600 option selection matching VICE `-rsuserbaud`/emulator
  logs, and repeated 4800 stress reloads were re-verified for this build.
- The Ultimate ACIA build has been verified in VICE with
  `-acia1 -acia1base 0xDE00 -acia1irq 2 -acia1mode 0 -myaciadev 0
  -rsdev1 <pty> -rsdev1baud 9600` against the PTY WiModem emulator:
  interactive startup skips the baud selector and reaches the home page
  without UP9600/WiModem wording; `G` URL entry fetches the local test page
  at fixed 9600 (`$DE02=$09`, `$DE03=$1E`, ACIA IRQ status reads); GET form
  editing/submission works; autostart navigation and reload work;
  `Q` quits with ACIA command `$02` and restores `$0314/$0315` to `$EA31`;
  a 1368-byte page fetched five times plus scrolling matched every line
  exactly with RTS flow control exercising the RX ring; and a real-world
  `http://frogfind.com/` autostart plus FrogFind search form submission
  loaded real search results through the host network. Physical Ultimate
  64 hardware validation (DE00/IRQ mapping, RTS pause, and modem settings
  above) is still required.
- Rendering benchmark runs cover plain text, simple tags, attributed
  links, horizontal rules and repeated page begin/end cycles; optimization
  changes reduced parser/render cost across all workloads compared with
  the pre-optimization build.

## Risks and remaining limitations

- The parser is intentionally a C64-sized subset of Lynx's parser, not a
  drop-in replacement for the full Lynx library. Adding further HTML
  features requires either extending the compact DTD/state machine or
  reclaiming more page/UI RAM.
- The 6502 target uses 16-bit `int` and fixed static buffers; attribute,
  tag and entity strings longer than the configured limits are truncated
  or ignored rather than dynamically allocated.
- Stack headroom in the default UP9600 build is tight (58 bytes between
  BSS end and the reserved stack region); future code or table additions
  should watch `build/lynx64-auto.map` with `od65` and the linker map and
  reclaim memory if needed. The Ultimate ACIA build has 1,869 bytes of
  BSS-to-stack headroom.
- The Ultimate ACIA build relies on the Ultimate's built-in MOS 6551
  emulation and RTS RX-handshake setting; it is PRG-only and its physical
  hardware behavior has not yet been validated on a real Ultimate 64.
  VICE mode 0 Normal must be used rather than SwiftLink mode 1 to match
  the U64 VHDL rate table.
- Continuation re-parses from the document start on every `N`, so links
  or forms that begin before a page boundary and continue onto the next
  page are subject to renderer boundary handling; hidden form fields are
  stored only for the displayed continuation page.
- The packed URL arena means long URLs consume the shared 1,664-byte arena
  faster than short ones; a page with many long URLs can reach the arena
  limit before the 32-URL cap.
- Serial transport remains raw 8N1 with no retransmission toward the
  C64. For UP9600, selected baud must match the modem and VICE
  `-rsuserbaud` setting. For the Ultimate build the rate is fixed at 9600
  and must match the modem/ACIA/VICE `-rsdev1baud`; the IRQ ring plus RTS
  flow control prevents RX overruns in VICE stress tests, but real
  hardware remains to be validated.
