# Issues

Open points, kept short; the design limits that are not going to change are on
the [wiki](https://github.com/PatrickH1999/kone/wiki) instead.

- [ ] __No connectors for the display and the keyboard.__ Their lines reach the
  backplane, but no board carries a socket, so the Arduino bridge is wired to
  the stack connector by hand as `kicad/README.md` describes.

- [ ] __No bill of materials export.__ `PARTS.md` is the list to order from;
  `kicad-cli sch export bom` would give a machine readable one and there is no
  target for it.

- [ ] __The boards have never been built.__ DRC says manufacturable, not
  working. The reset RC and the 1 MHz clock in particular are reasoned about
  rather than measured: Logisim cannot simulate the one, and nothing adds up
  the propagation delays for the other. J6 exists so the clock can be slowed
  down. `kicad/AUDIT.md` estimates the longest path at about 705 ns of the
  1000, and the SRAM's data hold after `WE#` rises at a few gate delays.

- [ ] __Torn status reads:__ with `-v1` and up the display process prints
  `cycle`, `PC` and (`-v2`) `cpu_msg` while the cpu process writes them, with
  no lock, so a status line can mix two cycles. Cosmetic; the R16-R19
  handshake itself is ordered by acquire/release.

- [ ] __Invalid opcode leaves kone hanging:__ the cpu process exits, but
  `main()` waits on the display and keyboard, which loop forever; the error
  went to stderr on the alternate screen and is gone once Ctrl-C restores it.

- [ ] __Orphaned children:__ killing only the parent (`timeout`, `kill PID`)
  leaves the three forks running, the cpu at 100 %; the klib test target works
  around it with `pkill -P`.

- [ ] __`basic`: no immediate statements.__ Only `RUN`, `LIST` and `CLEAR` are
  accepted without a line number; `PRINT 2 + 2` at the prompt is a syntax
  error, where a classic BASIC would run it.

- [ ] __`basic`: trailing tokens are ignored.__ Only `LET` reads an operator, so
  `PRINT A * B` prints `A` and says nothing about the `* B` behind it.

- [ ] __klib test cases go unreported.__ The harness scrapes `PASS:<case>` rows
  out of the display frames, and the display redraws at 20 Hz while the cpu runs
  flat out, so a test whose cases print in under a frame shows none of them:
  `mem`, `str_eq`, `int32_sub` and `float32_mod` report only their summary row.
  The verdict is unaffected -- it is read from that row -- but the report says
  nothing about what those four checked.

- [ ] __`kone -l` at `-v3`__ writes a few hundred MB per second, which is easy
  to point at a small filesystem by accident.
