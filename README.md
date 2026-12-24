# Omarchy Autocorrect

An experimental, English-only, offline spelling input method for Omarchy using the [makes-sense/keyboard-36kb](https://huggingface.co/makes-sense/keyboard-36kb) character model. It pairs single-edit vocabulary candidates with neural likelihood and a conservative keep-original decision. It is not a general grammar engine.

The model has 35,856 parameters, with 36,060 packed bytes. At build time the model scores its fixed public candidate vocabulary once. The resulting 120 KB score table avoids repeating candidate inference during typing; only a previously unknown current word requires model evaluation. The optional cache falls back to ordinary inference if invalid. An 82,154-word SCOWL-derived list protects additional valid English spellings without expanding the candidate search. No Python inference service, GPU, API key, or network connection is required during use. The desktop bar entry opens Fcitx configuration; it does not monitor text.

![Native Omarchy Autocorrect validation showing ordinary spelling correction and sensitive-field bypass](preview.png)

*Native Omarchy 4.6.2 validation using a synthetic Qt Quick text fixture. Both ordinary-input and sensitive-field tests passed.*

## Development status

Experimental prototype. Corrections currently apply only to lowercase ASCII words of 3–24 letters, on an ordinary space, including up to two trailing sentence punctuation marks. Known spellings, title case, acronyms, identifiers, mixed punctuation and non-ASCII characters are preserved. The neural decision must agree with the frequency-ranked candidate and exceed the confidence threshold. Multi-edit errors and context-dependent homophones are intentionally out of scope. Unlisted names may still be mistaken for typos; add them to your protected vocabulary. If an unfinished lowercase word needs to be committed unchanged, use Shift+Space in the active input method.

To avoid observing text outside the input method's own composition, it does not read surrounding text or the clipboard, retain typing history, send keystrokes to other applications, or log input. It bypasses contexts not advertising preedit plus spell-check or multiline text, and contexts flagged as sensitive, password, terminal, URL, email, numeric, name or spell-check-disabled. Applications may report incomplete capability flags; input methods cannot independently infer every field's purpose. Do not select this mode for secrets. Only the current bounded preedit is used, and unfinished composition may be discarded on focus loss. Do not enable as a default system-wide input method.

## Build and test

The standalone engine uses C++20, OpenSSL for integrity checks and the compact upstream C inference runtime. Verify the pinned files first:

```sh
(cd model && sha256sum -c SHA256SUMS)
make
make test
python3 tests/data_validation.py
python3 tests/stress.py
printf 'teh\nrecieve\n' | build/autocorrect-cli model
```

The CLI accepts text on standard input rather than shell arguments. This is a research interface and prints the result and timing for supplied test input; do not pipe personal text into a shared console.

## Fcitx 5 integration (manual setup)

On Omarchy, the native component requires Fcitx 5, CMake, OpenSSL development headers and a C++20 compiler. An explicit installation writes the addon and its registration files to Fcitx's configured system paths. The widget alone cannot do this. Build and inspect before installing:

```sh
cmake -S . -B build-fcitx -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build-fcitx
ctest --test-dir build-fcitx --output-on-failure
(cd model && sha256sum -c SHA256SUMS)
sudo cmake --install build-fcitx
```

Restart Fcitx through its tray configuration and add **Omarchy Autocorrect (English)** as an additional input method. Keep the normal keyboard layout available; switch to Autocorrect only when wanted. To protect additional lowercase words, put one word per line in `~/.config/omarchy-autocorrect/protected-words.txt` (or under `XDG_CONFIG_HOME`) and restart the input method. It never updates this file automatically.

## Omarchy bar and removal

The status-bar component is optional. Install the complete source folder as
an Omarchy plugin (the manifest and `BarWidget.qml` must remain at its root).
For a local checkout, use a new directory under
`~/.config/omarchy/plugins/io.github.ef-code.omarchy-autocorrect`, validate it
with `omarchy plugin validate <plugin-folder>`, then rescan
(`omarchy-shell shell rescanPlugins`) and enable it through Omarchy’s plugin
menu. The “Ab” bar entry opens the Fcitx configuration tool. It does not
enable autocorrection automatically.

To remove the widget, first disable it and remove the corresponding plugin
through Omarchy. To remove the native addon, switch back to the normal
keyboard input method and remove Autocorrect from the Fcitx configuration.
Close or restart Fcitx, then review the specific paths in
`build-fcitx/install_manifest.txt` and remove only those files if you are the
administrator who installed them. Restart Fcitx afterward. The optional
protected-word list is your own data and may be kept.

## Provenance

- Packed model and vocabulary: makes-sense/keyboard-36kb, immutable revision `f0d393261beae7d8d9214c6830b83f1c7a862eb0`, Apache-2.0. See the model card and `model/SHA256SUMS`.
- C inference engine: [Halo makes-sense firmware](https://github.com/narasim-teja/halo/tree/197ccdf4cb75ca472892194ec503da7a52685701/makes_sense/firmware/engine); source retained in `third_party/makes-sense` with the Halo license and Apache text. Small desktop changes clear the model cache and use automatic transient scratch. The original model weights remain unchanged.
- Additional valid-word lexicon: official [English Speller Database word lists](https://github.com/en-wl/wordlist-diff/tree/fb126c0b3666c73ee6e2e76a0302c3725cca0ac7), US and GB-ise lists at revision `fb126c0b3666c73ee6e2e76a0302c3725cca0ac7`, sorted unique lowercase ASCII words of at most 24 letters. See `model/SCOWL-Copyright`.
- Original plugin and adapter code: MIT; bundled materials retain their own licenses.

For measured performance and external diagnostic results, see [BENCHMARKS.md](BENCHMARKS.md). Confidence values are uncalibrated ranking statistics, not a guaranteed probability of correctness.
