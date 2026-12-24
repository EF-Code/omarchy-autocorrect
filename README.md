# Omarchy Autocorrect

An experimental, English-only, offline spelling input method for Omarchy using the [makes-sense/keyboard-36kb](https://huggingface.co/makes-sense/keyboard-36kb) character model. It pairs single-edit vocabulary candidates with neural likelihood and a conservative keep-original decision. It is not a general grammar engine.

The model has 35,856 parameters, with 36,060 packed bytes. At build time the model scores its fixed public candidate vocabulary once. The resulting 120 KB score table avoids repeating candidate inference during typing; only a previously unknown current word requires model evaluation. The optional cache falls back to ordinary inference if invalid. An 82,154-word SCOWL-derived list protects additional valid English spellings without expanding the candidate search. No Python inference service, GPU, API key, or network connection is required during use. The desktop bar entry opens Fcitx configuration; it does not monitor text.

![Omarchy Autocorrect typing experience (illustration)](docs/product-mockup.webp)

*[Native validation screenshot](preview.png) · [Benchmarks and measured behavior](BENCHMARKS.md)*

## Installation

Omarchy Autocorrect has two components: the native Fcitx 5 input method, which performs the corrections, and an optional Omarchy bar widget, which opens its configuration. Installing the widget alone does not install or activate the input method.

### 1. Install the prerequisites

On an updated Omarchy/Arch Linux system, install the build tools and Fcitx frontend packages you need:

```sh
sudo pacman -S --needed git base-devel cmake openssl fcitx5 fcitx5-configtool fcitx5-qt fcitx5-gtk
```

If you are new to Fcitx 5, follow the [official setup guide](https://fcitx-im.org/wiki/Setup_Fcitx_5/en) for your graphical session. Existing input methods and keyboard layouts should remain available.

### 2. Build and install the native input method

```sh
git clone https://github.com/EF-Code/omarchy-autocorrect.git
cd omarchy-autocorrect
(cd model && sha256sum -c SHA256SUMS)
cmake -S . -B build-fcitx -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build-fcitx
ctest --test-dir build-fcitx --output-on-failure
```

Review the source and test results before the following explicit, administrator-authorized installation. It writes the compiled addon, registration files and model data into the configured Fcitx system paths; the build itself does not need administrator permissions.

```sh
sudo cmake --install build-fcitx
```

Keep the checkout and its `build-fcitx/install_manifest.txt` for removal. If a build or test fails, stop and resolve the error before installing.

### 3. Enable and try Autocorrect

1. Restart Fcitx 5 from its tray or configuration tool, or start your configured Fcitx session if it is not already running.
2. Run `fcitx5-configtool`, find **Omarchy Autocorrect (English)** in the available input methods and add it. Keep your normal keyboard layout as well.
3. Open a compatible text editor, select Autocorrect using your configured Fcitx input-method switch, and type `teh` followed by a space. The expected correction is `the`.
4. Switch back to your ordinary keyboard input method when you no longer need autocorrection. Do not use Autocorrect for secrets or make it the default input method.

If text remains unchanged, confirm the Fcitx input method is selected in that application, that the application supports preedit and advertises a compatible input context, and consult `fcitx5-diagnose` for Fcitx setup issues. Application compatibility varies.

### 4. Optional Omarchy bar widget

After reviewing the repository, add the widget through **Setup → Plugins → Add**, or run:

```sh
omarchy plugin add https://github.com/EF-Code/omarchy-autocorrect --enable
```

This clones the current upstream code and enables the optional bar widget, not the native input method. The **Ab** widget opens Fcitx configuration. To use a reviewed local checkout instead, place the complete source folder at `~/.config/omarchy/plugins/io.github.ef-code.omarchy-autocorrect`, validate it with `omarchy plugin validate <plugin-folder>`, run `omarchy-shell shell rescanPlugins`, and enable it from the plugin menu.

### Protected words and removal

Add personal lowercase spellings one per line to `~/.config/omarchy-autocorrect/protected-words.txt` (or under `XDG_CONFIG_HOME`) and restart Fcitx 5. The input method never modifies this file automatically.

To remove the widget, disable and remove it through Omarchy's plugin menu. To uninstall the native addon, first switch to your ordinary keyboard layout and remove Autocorrect from Fcitx configuration. Close Fcitx, review the exact installed file paths in `build-fcitx/install_manifest.txt`, and remove only those files if you are the administrator who installed them. Restart Fcitx afterward. Your protected-word list may be kept.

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

## Provenance

- Packed model and vocabulary: makes-sense/keyboard-36kb, immutable revision `f0d393261beae7d8d9214c6830b83f1c7a862eb0`, Apache-2.0. See the model card and `model/SHA256SUMS`.
- C inference engine: [Halo makes-sense firmware](https://github.com/narasim-teja/halo/tree/197ccdf4cb75ca472892194ec503da7a52685701/makes_sense/firmware/engine); source retained in `third_party/makes-sense` with the Halo license and Apache text. Small desktop changes clear the model cache and use automatic transient scratch. The original model weights remain unchanged.
- Additional valid-word lexicon: official [English Speller Database word lists](https://github.com/en-wl/wordlist-diff/tree/fb126c0b3666c73ee6e2e76a0302c3725cca0ac7), US and GB-ise lists at revision `fb126c0b3666c73ee6e2e76a0302c3725cca0ac7`, sorted unique lowercase ASCII words of at most 24 letters. See `model/SCOWL-Copyright`.
- Original plugin and adapter code: MIT; bundled materials retain their own licenses.

For measured performance and external diagnostic results, see [BENCHMARKS.md](BENCHMARKS.md). Confidence values are uncalibrated ranking statistics, not a guaranteed probability of correctness.
