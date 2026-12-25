# Vendored from ARK-4 (v4.20.69 r206)

Copied unchanged from the ARK-4 release on Sam's card set-up (`the ARK-4 release folder PC/sdk/`), which matches
github.com/PSP-Archive/ARK-4 (checked against commit 7c03c37, Aug 2026).

- `ark_api.h`: only the prototypes and struct the launcher uses, copied out of ARK's `systemctrl.h`, `systemctrl_se.h` and `ark.h` (the full `systemctrl.h` clashes with the current pspsdk).
- `lib/libpspsystemctrl_user.a`: user-mode import stubs for the `SystemCtrlForUser` library (the functions live in ARK's
  SystemControl module on the console; this file only holds the import table).

Licence: ARK-4 and the PRO CFW code it builds on are GPL-3.0-or-later (see the header comments). Linking these stubs
into the launcher means a public release of the launcher's source would also need to be GPL-3.0 compatible. Fine for
Sam's own PSP and the video.
