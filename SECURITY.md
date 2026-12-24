# Security boundaries

This experimental plugin is intentionally opt-in. The bar widget opens the Fcitx
configuration tool; it never installs packages or enables an input method
automatically. The native addon only handles its own selected Fcitx input
context. It checks advertised capabilities before accessing its composition,
fails closed when the context is not eligible, never reads surrounding text
or the clipboard, and has no transport or telemetry. It does not automatically
learn or write personal vocabulary. The model and vocabulary are fixed,
bounded inputs. The adapter is not a security classifier and cannot detect
fields whose application incorrectly describes their purpose.

Report a potential security problem privately through GitHub's security reporting
mechanism if it is available. Do not include secret text or typing histories.
