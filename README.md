# Lynx64

A text-mode web browser for the Commodore 64, using a stock 40-column
VIC-II text screen and a WiModem/WiFi modem on the user-port RS-232
interface. A separate C64 Ultimate build uses the built-in MOS 6551 ACIA
modem emulation instead.

**Project status:** implemented and optimized for a stock 64 KB C64. The
UP9600 browser works end to end at 300, 1200, 2400, 4800 and 9600 baud
(4800 is the default), using a trimmed Lynx-derived SGML parser (`src/lynx/SGML.c`),
compact HTML DTD (`src/lynx/HTMLDTD.c`) and a streaming 40-column PETSCII
renderer. The separate C64 Ultimate ACIA build is fixed at 9600 baud and
has been verified in VICE's MOS 6551 ACIA emulation; physical Ultimate 64
hardware validation is still required. See [`docs/port-plan.md`](docs/port-plan.md)
for the parser port notes, memory map, optimizations and unsupported
features.

## Features

- Stock 40x25 VIC-II direct-screen C64 UI: title/header row, 21 content
  rows, link status row, message row and key-help row.
- Startup baud selection screen shown before the modem is opened in the
  UP9600 build (the Ultimate ACIA build skips it and uses fixed 9600):
  - 300, 1200, 2400, 4800 or 9600 baud, selectable with cursor up/down,
    `J`/`K` or keys `1`-`5`; `RETURN` accepts.
  - Default selection is 4800 baud (`MODEM_BAUD` at build time can set
    another default if needed). 9600 is available as an option, but 4800
    is the safer choice on a stock C64 where high-bitrate receive timing
    can drop bytes.
  - Shows the modem dial target (`host:port`) for the compiled autostart
    URL, or `(none - set URL with G)` for an interactive build.
  - No automatic baud probing or negotiation: the selected rate must
    match the attached modem/adapter and the VICE `-rsuserbaud` setting.
- Custom UP9600 serial driver in `src/up9600.s` (adapted from the
  CCGMS/Daniel Dallmann UP9600 driver):
  - UP9600 hardware probe, bit-reversal table, CIA#1 timer A serial
    transmit clock, CIA#2 timer B/PB7 receive bit clock, start-bit FLAG
    NMI and SDR byte-ready NMI, and a 256-byte receive ring buffer.
  - RTS flow control (disabled at 200 buffered bytes, re-enabled below
    50) so slow page rendering and parsing do not overflow the receive
    buffer.
  - Replaces the stock KERNAL RS-232 bit-banging path; the KERNAL 60 Hz
    timer is moved to CIA#1 timer B while the driver is active and the
    original vectors/timer state are restored on stop.
- Separate C64 Ultimate / C64 Ultimate 64 ACIA build (`make ultimate`):
  - Uses the Ultimate's built-in emulated MOS 6551 ACIA at `$DE00` with
    the Modem Settings **ACIA (6551) Mapping** set to **DE00/IRQ**.
  - Fixed 9600 baud, 8N1 (`$DE03 = $1E`); skips the startup baud selector
    and ignores `MODEM_BAUD` at build time.
  - IRQ-driven 256-byte receive ring (`src/acia6551.s`) with RTS flow
    control: pauses RX at 192 buffered bytes, resumes below 64, chains the
    KERNAL `$0314` IRQ vector, and resets the ACIA/restores the vector on
    quit. No NMI mapping is used.
  - Built as PRG files only (`build/lynx64-u64.prg`,
    `build/lynx64-u64-auto.prg`); excludes `src/up9600.s` so the UP9600
    and ACIA drivers never share memory or symbols.
- Lynx-derived streaming HTML parser and 40-column PETSCII renderer:
  - The tokenizer/parser in `src/lynx/SGML.c` preserves the relevant
    Lynx `SGML.c` state-machine structure: DTD binary-searched tag/attribute
    lookup, start/end tags, quoted and unquoted attributes, named and
    numeric entities, comments, doctype/internal subsets, processing
    instructions, literal elements, and static element-stack recovery for
    omitted or misnested tags (including auto-closing an open anchor or
    paragraph), plus flushing of unterminated literal/tag/entity text at
    EOF. It uses fixed static buffers, a 12-entry element stack plus one
    overflow slot, and no heap allocation.
  - Fast parser paths bypass the character state machine for ordinary
    attribute-free tags, common attribute lists, text runs and tag-name
    lookups while preserving the full state machine as the fallback for
    unusual or chunk-split markup.
  - The compact DTD/entity table in `src/lynx/HTMLDTD.c` contains 93
    sorted HTML elements and common HTML entities. Retained attributes
    are `a href`, `form action,method` and `input name,type,value`; `img`
    is recognized as an empty element but images are intentionally not
    rendered.
  - Supported rendering: `title` (shown in the header), `h1`-`h6`
    (uppercase headings), `p`, `br`, `hr`, `pre`/`xmp`/`listing`,
    `blockquote`, block containers (`div`, `section`, `article`,
    `header`, `footer`, `main`, `aside`, `nav`, `figure`, `figcaption`,
    `form`, `fieldset`, `address`, `center`, `dl`/`dt`/`dd`),
    `ul`/`ol`/`li` with nesting, and simple `table`/`tr`/`td`/`th` rows
    with cell separators.
  - GET forms: `form action`/`method`, text-like `input` controls
    (`text`, `search`, `email`, `url`, `tel`, `number`), hidden inputs and
    submit buttons. Text boxes render inline as `[value]` padded to 24
    columns and wrap to their own line; submit buttons render as
    `[label]`; `select`/`option` text is suppressed. Editable text fields
    keep their page line/column position updated after editing. Submitting
    URL-encodes field names and values (including hidden fields), appends
    to an existing query string with `?`/`&`, and rejects `POST` forms with
    a clear message.
  - `a href` links with relative, root-relative, query/fragment and
    absolute `http://` resolution; entities in `href` values are decoded;
    non-HTTP schemes are rejected.
  - HTML comments, doctype declarations and processing instructions are
    ignored; `script` and `style` bodies are skipped; unknown tags are
    ignored while their text content is kept. `<img>` is an ignored empty
    element (no alt text and no image support).
  - Word wrapping, mixed-case text, and a compact entity map for
    `&amp;`, `&lt;`, `&gt;`, `&quot;`, `&apos;`, `&nbsp;`, `&copy;`,
    `&reg;`, `&trade;`, `&mdash;`, `&ndash;`, `&hellip;`, `&laquo;`,
    `&raquo;`, curly quotes, `&bull;`, `&middot;`, `&times;`, `&divide;`,
    `&shy;`, decimal numeric references and hex numeric references.
  - Rendering hot paths use buffered text emission, pointer-based line
    and row access, mark-free line copies when a line has no controls,
    a compact packed URL arena for links and form actions, and a 6502
    screen-scroll routine (`src/scroll.s`) that copies both screen RAM
    and color RAM one row at a time using indexed 256-byte blocks.
- Hayes AT networking over UP9600:
  - `AT`, `ATE0`, `ATDT host:port` dialing, `+++`/`ATH` fallback hangup,
    and `CONNECT` / `NO CARRIER` / `BUSY` / `ERROR` result handling.
  - HTTP/1.0 `GET` with `Connection: close`; `301`/`302`/`303`/`307`
    redirects (up to 4), `Content-Type` handling for HTML and
    `text/plain`, and `HTTP error NNN` messages.
  - Response headers are filtered directly as they stream in: only the
    status line and needed headers (`Location`, `Content-Type`,
    `Transfer-Encoding`) are kept, so modern sites with large security or
    cookie headers do not overflow the C64 header buffer. The URL buffer
    is reused as the body receive buffer.
  - Body reading is close-delimited in 64-byte chunks into the streaming
    parser, with a fast `NO CARRIER` scan that also handles the result
    code split across chunks. While the body is loading, the message row
    shows a `Loading [####....]` progress bar.
  - Pages longer than 128 rendered lines stop rendering and keep draining
    the response until `NO CARRIER`, so the modem returns to command mode
    cleanly before the next dial. Pressing `N` re-fetches the current URL
    and renders the next 128-line continuation page, with status and
    scroll line numbers continuing across pages.
- Keyboard controls (browser):
  - `RETURN` opens the selected link, edits and submits the selected text
    box, or submits the selected submit button.
  - `SPACE` cycles forward and `P` cycles backward through links, text
    boxes and submit buttons (both wrap).
  - Text boxes open a message-row editor with `DEL`/backspace and
    `RUN/STOP` cancel; `RETURN` saves and submits the form. The URL prompt
    supports `RETURN` go, `DEL` erase and `RUN/STOP` clear line.
  - `B` back, `H` home, `R` reload, `G` URL prompt (prefilled with the
    current URL, or `http://frogfind.com/` on the built-in home page),
    `N` next continuation page, `J`/`K` or cursor up/down scroll, `Q`
    quit to BASIC.
- Built-in home page shown by the interactive build with a
  FrogFind-powered search box (`http://frogfind.com/`, input `q`), a
  keymap for the browser controls, and a link to The Old Net
  (`http://theoldnet.com/`).

## Requirements

- cc65 toolchain. A locally built cc65 (V2.19) is vendored in
  `third_party/cc65`; the build uses `third_party/cc65/bin/cl65`.
- Python 3 for the start-URL generator (`tools/mkstarturl.py`) and
  cassette packager (`tools/prg2tap.py`).
- `c1541` from VICE to build the plain D64 image (`make dist`).
- A C compiler for the vendored `cc1541` tool (any `cc`, used by
  `make transwarp`).
- On real hardware: a C64 with a WiModem-compatible Hayes modem on the
  user port wired for UP9600 (300-9600 baud selected manually), or a
  C64 Ultimate / Ultimate 64 with its built-in ACIA modem emulation
  configured as described below (fixed 9600 baud).
- VICE (`x64sc`) is optional for emulator use (connect `rs232net` to a
  real or emulated WiModem, or use its MOS 6551 ACIA emulation for the
  Ultimate build).
- `tools/wimodem_emulator.py` (Python 3) is available for testing the
  Hayes/WiModem protocol over a PTY/TCP bridge without physical hardware.

## Build

```sh
make                 # build/lynx64.prg (interactive UP9600, 4800 default)
make autostart       # build/lynx64-auto.prg (opens START_URL)
make autostart START_URL=http://example.com/
make MODEM_BAUD=1200 autostart   # change UP9600 startup-screen default baud
make ultimate        # build/lynx64-u64.prg + build/lynx64-u64-auto.prg
make ultimate START_URL=http://example.com/   # Ultimate ACIA, fixed 9600
make dist            # build/lynx64.d64 (stock KERNAL) + build/lynx64.tap
make transwarp       # build/lynx64-tw.d64 (Transwarp fastloader disk)
make clean
```

`START_URL` is empty by default, so `make autostart` / `make ultimate`
show the built-in home page. Set it to open a specific page at boot
(e.g. `make ultimate START_URL=http://example.com/`). The Makefile tracks
`START_URL` and `MODEM_BAUD` with stamp files, so switching default baud
or start URL automatically rebuilds the affected targets. `MODEM_BAUD`
selects the UP9600 build's initial startup-screen selection and must be
one of 300, 1200, 2400, 4800 or 9600. The Ultimate ACIA build is fixed at
9600 baud and ignores `MODEM_BAUD`.

`make dist` builds the two packaged C64 artifacts:

- `build/lynx64.d64` — plain 1541 disk image loaded with the stock KERNAL,
  containing `LYNX64` (interactive build, first directory entry) and
  `LYNX64-AUTO` (autostart build).
- `build/lynx64.tap` — C64 cassette image with a Turbo Tape fast loader,
  carrying the primary interactive `LYNX64` program as a single turbo
  payload (`LYNX64-AUTO` remains on the D64 only).

The TAP starts with a standard KERNAL-format bootstrap block containing a
`10 SYS 2061` BASIC stub, a small relocator at `$080D`, and the 178-byte
Turbo Tape loader (`tools/taploader.s`) relocated to `$0200`. Once the
KERNAL loads that bootstrap, the loader takes over automatically and reads
the browser as a Turbo Tape stream (pilot `$02`, countdown `$09..$01`,
block ID, start/end address header, payload and XOR checksum). It uses
216-cycle `0` pulses and 328-cycle `1` pulses measured with CIA#2 timer A
against a 272-cycle threshold, blanks the display during the transfer so
VIC-II badline stalls cannot corrupt pulse timing, verifies the XOR
checksum, then restores the display and ROM configuration and jumps to
`$080D`. Load it from BASIC with `LOAD` / `RUN` (or let VICE autostart the
TAP); the loader switches to turbo speed after the short KERNAL bootstrap.

`make transwarp` builds a third packaged artifact:

- `build/lynx64-tw.d64` — Transwarp fastloader disk by Krill/Plush
  (~50x stock speed, ~19 KB/s on a 1541), containing `LYNX64` and
  `LYNX64-AUTO` encoded in Transwarp format plus the `transwarp v0.86`
  boot PRG. Load it from BASIC with `LOAD"LYNX64",8,1` (or
  `LOAD"LYNX64-AUTO",8,1`); the boot PRG auto-starts and the loader runs
  the Transwarp-encoded files. This image uses the Transwarp GCR-derived
  format (223-byte blocks), so it needs a 1541 (or accurate drive
  emulation with true drive on) and must not be `VALIDATE`d.

The Transwarp image is created with the MIT-licensed `cc1541` tool
vendored in `third_party/cc1541` (source + bundled `transwarp-v086.prg`
boot file), which `make transwarp` builds with the local C compiler and
runs. The disk is verified in VICE with `-drive8truedrive`.

All browser and parser sources are compiled with size-oriented cc65 `-O`
flags and linked with a 768-byte stack (`__STACKSIZE__=768`); the browser
and parser are iterative, so the CPU stack use stays small. See
`build/lynx64-auto.map` for the current layout; keep watching the BSS
headroom before the reserved stack when adding code or tables.

## Live search with FrogFind

HTTPS/TLS is not supported on the C64 build (sites like `duckduckgo.com`
redirect plain-HTTP requests to HTTPS). Use **FrogFind**
(`http://frogfind.com/`), an HTTP search front-end that returns
retro-friendly result and article pages:

```sh
make autostart START_URL='http://frogfind.com/?q=commodore+64'
```

Or use the search box on the built-in home page, or at the interactive `G`
prompt enter `http://frogfind.com/?q=commodore+64`.

## Controls

| Key | Action |
| --- | --- |
| `RETURN` | Open selected link, edit/submit selected text box, or submit selected button |
| `SPACE` | Select next link, text box or submit button (wraps) |
| `P` | Select previous link, text box or submit button (wraps) |
| `B` | Go back in history |
| `H` | Return to the built-in home page |
| `R` | Reload current page |
| `N` | Fetch the next 128-line continuation of a truncated page |
| `G` | Enter URL prompt (prefilled with current URL, or FrogFind on home) |
| `RUN/STOP` | In URL prompt: clear input line; in text editor: cancel edits |
| `DEL` / backspace | In URL prompt or text editor: erase last character |
| `J` / cursor down | Scroll down one line |
| `K` / cursor up | Scroll up one line |
| `Q` | Quit browser and return to BASIC |

## Real hardware notes

- Transfer `build/lynx64.prg` or `build/lynx64-auto.prg` to a disk/SD2IEC
  image and load/run it from BASIC (`LOAD"LYNX64-AUTO.PRG",8,1` then
  `RUN`), or write `build/lynx64.d64` to a 1541 disk image. The D64
  contains `LYNX64` and `LYNX64-AUTO` as plain PRGs for the stock KERNAL;
  load either one with `LOAD"LYNX64",8,1` followed by `RUN` (or
  `LOAD"LYNX64-AUTO",8,1` for the autostart build).
- On a real 1541, write `build/lynx64-tw.d64` for fast loading instead:
  `LOAD"LYNX64",8,1` auto-starts the Transwarp loader (see above). Do not
  run `VALIDATE` on Transwarp disks.
- For cassette use, write `build/lynx64.tap` to tape (or attach the TAP in
  VICE), then `LOAD` and `RUN`. The bootstrap loads at normal KERNAL speed
  and the built-in Turbo Tape loader reads the browser automatically. The
  TAP carries the interactive `LYNX64` build only; use the D64 for
  `LYNX64-AUTO`.
- The UP9600 driver assumes the UP9600 user-port wiring and a
  WiModem-compatible modem configured to the same baud rate. There is no
  automatic baud detection: at the startup screen choose the rate the
  modem actually uses (300, 1200, 2400, 4800 or 9600; default 4800).
  Prefer 4800 for reliable operation; 9600 is selectable but more
  sensitive to receive-timing/interrupt latency on a stock C64.
- Configure the WiModem/adapter manually (for example with a terminal at
  its current speed) to the matching rate; the C64 driver's CIA timer
  values are derived from the selected startup baud.
- Powering off / resetting returns cleanly to BASIC; `Q` stops the
  driver and restores the KERNAL IRQ/NMI vectors, timers and CIA state.

### Ultimate 64 / C64 Ultimate setup (ACIA build)

Use `make ultimate` (optionally with `START_URL=...`) to build
`build/lynx64-u64.prg` and `build/lynx64-u64-auto.prg`. These are PRG-only
artifacts; no D64/TAP or UP9600 user-port wiring is involved. Copy the
chosen PRG through the Ultimate menu/SD2IEC and run it. The build has no
startup baud selector and always uses fixed 9600 baud, 8N1; there is no
automatic negotiation, so the modem/network side must also use 9600.

In the Ultimate 64 **Modem Settings**:

- **ACIA (6551) Mapping**: `DE00/IRQ` (IRQ mapping is required; NMI
  mapping is not supported by this build).
- **Hardware Mode**: `SwiftLink` (default).
- **RTS Handshake (Rx)**: `Enabled` (default and required--the driver
  uses RTS to pause RX at the ring high-water mark, preventing dropped
  bytes during page rendering).
- Keep **Drop connection on DTR low** enabled (`DTR` low ends the
  connection cleanly) and leave the other handshaking defaults intact.

For VICE testing, emulate the Ultimate ACIA in Normal mode:

```sh
x64sc -default -autostartprgmode 1 -autostart build/lynx64-u64-auto.prg \
  +sound -sounddev dummy -remotemonitor \
  -acia1 -acia1base 0xDE00 -acia1irq 2 -acia1mode 0 -myaciadev 0 \
  -rsdev1 <pty-or-device> -rsdev1baud 9600
```

`-acia1mode 0` selects VICE's Normal 6551 baud table, matching the
Ultimate 64 VHDL ACIA; VICE SwiftLink mode 1 doubles rates and does not
match. The ACIA implementation (both VHDL and VICE) has a one-byte RX
holding register with no FIFO, so the driver's IRQ ring and RTS pause are
important at 9600. This path has been validated in VICE with the local
modem emulator, including autostart/interactive fetch, real-world
FrogFind search, repeated stress reloads, form submission and quit/reset;
validation on physical Ultimate 64 hardware is still pending.

## Known limitations

- The parser is a trimmed Lynx-derived `SGML.c` plus compact
  `HTMLDTD.c`, not full Lynx. Omitted Lynx machinery includes full
  character-set/Unicode conversion, CJK/EUC/SJIS handling, pretty-source
  and trace output, `SELECT`/`OBJECT` alternate handling, dynamic
  chunks/heap allocation, marked-section includes and cookie/CSI hacks.
  See [`docs/port-plan.md`](docs/port-plan.md).
- The renderer handles the tags listed above; other DTD tags are parsed
  but treated as unstyled containers, and a few tags outside the compact
  DTD are treated as unknown tags. Inline emphasis (`b`, `i`, etc.) is
  not styled. Retained attributes are limited to `a href`,
  `form action,method` and `input name,type,value`; all other attributes
  are parsed and ignored. There is no image rendering (an `img` element
  produces no output).
- Forms are GET-only. Supported inputs are text-like
  (`text`/`search`/`email`/`url`/`tel`/`number`), hidden and submit
  controls; `POST` methods are detected and rejected on submission.
  `select`/`option` text is suppressed and submit-button `name`/`value`
  pairs are not submitted. Text fields use fixed 24-column inline boxes;
  there are no checkboxes, radio buttons, textareas, file uploads or
  client-side validation.
- The entity map covers 26 common named entities plus numeric ASCII
  characters and a small set of Latin-1/punctuation approximations.
  Named and numeric entities are decoded in text and in `a href` values
  (attribute references include their terminating `;`). Unknown named or
  numeric entities are emitted literally; raw characters without a
  PETSCII printable mapping are dropped.
- HTTP only. HTTPS/TLS is rejected with a clear message; there is no TLS
  support on the C64 build. Sites like `duckduckgo.com` redirect plain-HTTP
  requests to HTTPS; use FrogFind (`http://frogfind.com/`) for live
  searching, or a host-side HTTPS gateway.
- `Transfer-Encoding: chunked` is rejected (`Chunked transfer not
  supported`). Bodies are read until `NO CARRIER` / idle gap / page fill,
  even when `Content-Length` is present.
- No cookies, authentication, JavaScript, CSS, frames, `base href`, image
  decoding or POST submission.
- Fixed limits: 128 rendered lines per page (truncated with a status
  message; `N` re-fetches and continues with the next 128 lines), 32
  URLs/controls, 8 form fields, 4 forms, 8 history entries,
  40-column title/header, `MAX_URL` 96 bytes, 1,664-byte packed URL arena
  (32 offsets), 4 link-mark runs per rendered line, form field name 12
  bytes and value 40 bytes, parser tag/attribute/entity buffers 95 bytes,
  parser element stack depth 12 plus one overflow slot, response header
  line 128 bytes and 64-byte streaming body chunks.
- Character set is PETSCII/screen output with Latin-1-ish ASCII input;
  unsupported characters are dropped by the renderer.
- The C64-to-modem serial hop is raw 8N1 with no error-correcting
  protocol. The UP9600 driver and RTS flow control prevent overruns at
  the supported rates (300-9600; 4800 is the recommended default), but
  at very high rates an occasional serial byte can still be lost due to
  C64 receive-timing/interrupt latency, and a byte corrupted or lost on the
  final serial hop cannot be reconstructed by the browser; the WiModem
  has no retransmission mechanism toward the C64 in AT data mode.

## Project layout

| Path | Purpose |
| --- | --- |
| `src/config.h` | Screen layout, feature limits and `MODEM_BAUD` default |
| `src/main.c` | URL fetch, HTTP request/header/body parsing, form submission, history, key loop |
| `src/up9600.s` | Custom UP9600 user-port serial driver (UP9600 build, 300-9600 baud) |
| `src/acia6551.s` | MOS 6551 ACIA driver for the Ultimate build (fixed 9600, IRQ/RTS flow control) |
| `src/modem.c`, `src/modem.h` | Shared Hayes AT driver; selects UP9600 or ACIA transport |
| `src/rs232.s` | Keyboard input wrapper (`GETIN`) |
| `src/ui.c`, `src/ui.h` | 40x25 direct-screen drawing, baud selection, control selection, URL/text editors |
| `src/scroll.s` | Fast 6502 content-area scroll (screen RAM and color RAM) |
| `src/html.c`, `src/html.h` | `HTStructured` renderer callbacks, form controls and 40-column page layout |
| `src/lynx/SGML.c` | Trimmed Lynx-derived SGML/HTML parser with fast paths |
| `src/lynx/HTMLDTD.c` | Compact 93-tag HTML DTD and entity table |
| `src/lynx_compat/` | Minimal Lynx-compatible types/stream/SGML headers for cc65 |
| `src/url.c`, `src/url.h` | URL parsing, input completion, relative resolution |
| `src/page.c`, `src/page.h` | Page line/mark/control/field storage and packed URL arena |
| `src/util.c`, `src/util.h` | PETSCII/ASCII conversion and string helpers |
| `src/start_url.c` | Empty default start URL for interactive build |
| `tools/mkstarturl.py` | Generates autostart URL C source |
| `tools/wimodem_emulator.py` | PTY/TCP Hayes/WiModem emulator for VICE tests |
| `tools/mkd64.py` | Builds the plain D64 image with `c1541` |
| `tools/taploader.s`, `tools/taploader.cfg` | 178-byte Turbo Tape loader assembled for `$0200` |
| `tools/prg2tap.py` | Builds the fast-loader `.tap` from the loader and PRG |
| `third_party/cc1541` | Vendored cc1541 (MIT) + `transwarp-v086.prg` boot file for the Transwarp disk |
| `docs/port-plan.md` | Parser port notes, memory map, optimization notes and limitations |
| `third_party/lynx` | Vendored Lynx source tree used as parser reference |
