# 0009: a list layout for the rail, and a USB icon (2.3.0)

The MinPocket recovery has five categories. `mp_ui_rail()` shares its height between the items, which spreads five
items over the whole screen; the owner asked for a regular list. A new function with a props struct keeps the old call
and its layout unchanged. The recovery's status bar also shows the cable connection, so the status meters gain USB, drawn like the battery and Wi-Fi.
