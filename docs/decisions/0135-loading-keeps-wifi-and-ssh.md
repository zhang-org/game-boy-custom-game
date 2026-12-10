# 0135: Loading a new version keeps Wi-Fi and SSH (Adam, 2026-12-10)

Changes one detail of 0131.

When a new card version starts on a Miyoo, `christmas_park_settings.sh` puts the gift's settings back (theme, sound, sleep...). Until now that also switched Wi-Fi off, so Adam's Miyoos dropped off his hotspot after every update, and SSH could no longer reach them.

**Decision:** the gift's settings never change Wi-Fi. The script keeps the "wifi" value the Miyoo had. A brand-new Miyoo has Wi-Fi off anyway, so a fresh gift card still starts with it off. Saved networks (`/appconfigs/wpa_supplicant.conf`, inside the Miyoo) and SSH (`.tmp_update/config/.sshState`) are never touched by make-card, the settings script or loading over SSH.
