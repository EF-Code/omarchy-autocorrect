# Security boundaries

Enabling this plugin builds a native Fcitx input method from local source and registers it for the current user. Fcitx loads the shared library into its own process. A simple keyboard profile uses shared activation across applications by default. The service changes activation through the session controller and stores the previous settings for removal. It receives no typing events.

The input method operates on the current composition in fields that support preedit. It skips password, sensitive, terminal and spell-check-disabled contexts when the application advertises them. Applications may supply incomplete hints. Autocorrect has no clipboard access, surrounding-text lookup, typing history, telemetry or network service.

Report a potential security problem privately through GitHub's security reporting
mechanism if it is available. Do not include secret text or typing histories.
