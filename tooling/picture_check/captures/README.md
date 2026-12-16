# Kept captures

Views saved in play with F9 in god mode (`MMORPGOLF_GOD=1`) where a picture fault
was seen, or that the game saved itself on finding a pixel that is not finite
(`fault_<time>_<frame>.json`). `mmorpgolf-picture-check --captures` replays every
`.json` here, fails on any pixel that is not finite and lists those past the smear
threshold (see the README one level up). Copy the `.json` from the game's pref
directory (`captures/`); the `.f32` beside an F9 capture is the frame as seen and
need not be kept.
