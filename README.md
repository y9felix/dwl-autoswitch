# dwl-autoswitch

Native C99 English (`us`) <-> Russian (`ru`) automatic keyboard layout switcher for `dwl` (Wayland).

Detects mistyped layout within 1–2 words on word boundaries (`Space` or `Enter`), deletes the mistyped characters, switches `dwl`'s active XKB group, and replays the recorded keycodes under the target layout.

## Features

- **Zero external dependencies:** Pure C99 header (`autoswitch.h`) using static lookup tables and `1.7 KB` EN/RU bigram matrices; zero heap allocations.
- **Word-boundary detection:** Evaluates 1–2 word buffers on `Space`/`Enter` using impossible-cluster checks and EN/RU bigram log-likelihood scoring.
- **CLI & code safe:** Ignores tokens with digits or code symbols (`_`, `-`, `/`, `=`, `+`, `*`, `$`, `\`) and single-word tokens `<= 2` chars without layout-impossible characters.
- **Focus & edit aware:** Resets cleanly on `focusclient()`, pointer clicks, modifier shortcuts, and navigation keys; handles `BackSpace` edits mid-word.
- **`F11` revert:** `revertautoswitch` restores the original layout and keystrokes if an auto-switch misfires.

## Files

- `autoswitch.h`: Pure C99 keycode mapping, EN/RU detector, 2-word buffer, and revert state machine.
- `dwl_autoswitch.h`: `wlroots`/XKB keyboard group and keycode replay integration for `dwl`.
- `dwl-autoswitch.patch`: Minimal patch wiring `dwl_autoswitch.h` into `dwl.c` and `Makefile`.
- `tests/test_autoswitch.c`: Standalone unit tests for the detector and state machine.
- `tests/test_words.c`, `tests/test_sentences.c`: 1,000-word and scrambled EN/RU sentence benchmarks.

## Installation

Copy `autoswitch.h` and `dwl_autoswitch.h` into your `dwl` source directory and apply the patch:

```sh
cp autoswitch.h dwl_autoswitch.h /path/to/dwl/
patch -d /path/to/dwl -p1 < dwl-autoswitch.patch
```

Add the `F11` revert binding to `keys[]` in `config.h`:

```c
{ 0, XKB_KEY_F11, revertautoswitch, {0} },
```

Then build and install `dwl`:

```sh
make && sudo make install
```

## Testing

```sh
make test
```

## License

MIT License.
