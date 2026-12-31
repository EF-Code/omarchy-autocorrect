# Omarchy Autocorrect

An experimental, English-only, offline spelling input method for Omarchy using the [makes-sense/keyboard-36kb](https://huggingface.co/makes-sense/keyboard-36kb) character model. It previews corrections inline and commits them as you type a word separator. It is not a general grammar engine.

The model has 35,856 parameters, with 36,060 packed bytes. At build time the model scores its fixed public candidate vocabulary once. The resulting 120 KB score table avoids repeating candidate inference during typing; only a previously unknown current word requires model evaluation. The optional cache falls back to ordinary inference if invalid. An 82,154-word SCOWL-derived list protects valid spellings and supplies corrections for longer words. No Python inference service, GPU, API key, or network connection is required during use. The desktop bar entry switches input methods; it does not monitor text.

![Omarchy Autocorrect typing experience (illustration)](docs/product-mockup.webp)

*[Native validation screenshot](preview.png) · [Benchmarks and measured behavior](BENCHMARKS.md)*

## Install on Omarchy

Enable the plugin through **Setup → Plugins → Add** or from a terminal. Use a revision containing `AutocorrectService.qml` and `scripts/setup.py`.

```sh
omarchy plugin add https://github.com/EF-Code/omarchy-autocorrect --enable
```

The service builds the English input method and its offline dictionary under `~/.local/lib/omarchy-autocorrect`, registers it in your Fcitx 5 user data directory and restarts Fcitx when the registration changes. The first build takes a little time. Later logins reuse the compiled module. The build runs as your user and needs Python 3, CMake, a C/C++ toolchain, OpenSSL, Fcitx 5 and its application frontends. If your installation lacks them, install the prerequisites below before enabling the plugin.

On a single keyboard profile, setup adds Autocorrect, turns on **Activate input method by default** and sets **Share Input State** to **All**. This makes the selection follow you between applications. If you already use multiple layouts or engines, the plugin adds Autocorrect to the current group and preserves your switching preferences. Select it with **Ab** in that group.

Open a new document and type `neme ` or `percaptive `. Expect `name ` or `perceptive `. Press **Shift+Space** to keep the original word. Click **Ab** to switch input methods. Right-click for Fcitx configuration.

### Application coverage

Applications must use an Fcitx frontend and support inline composition. Ordinary single-line and multiline editors are eligible. Applications using raw keyboard events, their own input stack or disabled composition can bypass Fcitx. Existing applications may need to reopen after a frontend is installed. Passwords, terminals and other specially marked fields are excluded. Some applications omit field hints.

To retry setup from a local checkout, run `python3 scripts/setup.py install`. The installer retains an existing registration and records only the activation preferences it changes. Disabling the plugin requests removal. To restore those settings manually, run `python3 ~/.local/lib/omarchy-autocorrect/setup.py remove` while Fcitx is running. A previous system installation may still be available afterward.

## Manual native installation

For a system-wide build without the Omarchy service, use the following steps.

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
3. Open a compatible text editor, select Autocorrect using your configured Fcitx input-method switch, and type `percaptive`. The underlined composition should show `perceptive`. Press Space to commit it, or Shift+Space to keep the spelling you typed.
4. Switch back to your ordinary keyboard input method when you no longer need autocorrection. Use a regular keyboard for secrets.

If text remains unchanged, confirm the Fcitx input method is selected in that application, that the application supports preedit and advertises a compatible input context, and consult `fcitx5-diagnose` for Fcitx setup issues. Application compatibility varies.

### Protected words and removal

Add personal lowercase spellings one per line to `~/.config/omarchy-autocorrect/protected-words.txt` (or under `XDG_CONFIG_HOME`) and restart Fcitx 5. The input method never modifies this file automatically.

For a manual system installation, first switch to your ordinary keyboard layout and remove Autocorrect from Fcitx configuration. Close Fcitx, review the exact installed file paths in `build-fcitx/install_manifest.txt`, and remove only those files if you are the administrator who installed them. Restart Fcitx afterward. Your protected-word list may be kept.

## Typing behavior

Type an English word of 3–24 ASCII letters in lowercase or with one initial capital. The preview waits while the letters could still form a known word. Space commits the correction. Enter and Tab commit it and pass through to the application. Up to two trailing sentence marks are preserved. Backspace edits the original spelling, Escape cancels the composition, and Shift+Space inserts the original plus a space. Continuing into a domain or identifier restores the literal spelling.

Known and protected words stay intact. For an unknown word of seven or more letters, a unique single-edit match across both vocabularies with the same first letter wins directly. Other candidates use the ranked dictionary and character model. For typos of five letters or fewer with exactly two ranked candidates, the model can accept an 85% score when both rankings agree on a top-500 word and the alternative ranks at least ten times lower. The usual cutoff is 90%. Names outside the dictionaries can still be changed. Multi-edit mistakes and correctly spelled homophones can be missed.

The addon uses only its current composition. It does not read surrounding text or the clipboard, retain typing history, inject keystrokes, or log input. Fcitx and the application control what happens to unfinished composition on focus changes.

## Build and test

The standalone engine uses C++20, OpenSSL for integrity checks and the compact upstream C inference runtime. Verify the pinned files first:

```sh
(cd model && sha256sum -c SHA256SUMS)
make
make test
python3 tests/first_use.py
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
