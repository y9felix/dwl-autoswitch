# dwl-autoswitch

Native C99 English (`us`) <-> Russian (`ru`) automatic keyboard layout switcher for `dwl` (Wayland).

Detects mistyped layout within 1–2 words on word boundaries (`Space` or `Enter`), deletes the mistyped characters, switches `dwl`'s active XKB group, and replays the recorded keycodes under the target layout.

## Features

- **Zero external dependencies:** Pure C99 header-only core (`autoswitch.h`) with static lookup tables, `1.7 KB` EN/RU bigram matrices, and a `6 KB` trigram residual table. Heap allocation is used only for the user exclusion list and keyboard listeners.
- **Word-boundary detection:** Evaluates 1-2 word buffers on `Space` and `Enter` using impossible-cluster checks, EN/RU bigram scoring, and trigram residuals.
- **CLI and code safe:** Ignores tokens with digits or code symbols (`_`, `-`, `/`, `=`, `+`, `*`, `$`, `\`), skips short all-caps and camelCase identifiers, and avoids flipping English code, domains, filenames, brackets, and punctuated contractions.
- **Focus and edit aware:** Resets cleanly on `focusclient()`, pointer clicks, modifier shortcuts, and navigation keys; handles `BackSpace` edits mid-word.
- **`F11` revert and manual flip:** `revertautoswitch` reverts an auto-switch misfire and persists the token to `$XDG_DATA_HOME/dwl-autoswitch/exclusions.bin` (falling back to `~/.local/share/dwl-autoswitch/exclusions.bin`), or converts the last missed word when no auto-switch is pending.

## Files

- `autoswitch.h`: Pure C99 keycode mapping, EN/RU detector, 2-word buffer, exclusion table, and revert state machine.
- `dwl_autoswitch.h`: `wlroots`/XKB keyboard group, exclusion persistence, and keycode replay integration for `dwl`.
- `dwl-autoswitch.patch`: Minimal patch wiring `dwl_autoswitch` into `dwl.c` and `Makefile`.
- `tests/test_autoswitch.c`, `tests/test_persistence.c`: Unit, state-machine, OOM, persistence, and `dwl` hook tests.
- `tests/test_words.c`, `tests/test_sentences.c`, `tests/test_realworld.c`: Word, scrambled sentence, Zipf top-2000, Tatoeba sentence, and slang/CLI benchmarks.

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
make bench
```

## License

MIT License.
