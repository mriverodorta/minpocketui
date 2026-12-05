# Golden images

Only **synthetic** fixtures live here: images rendered by the tests from code and the default tokens. Never add
device screenshots, game artwork or other captured images.

Every file must be listed in `SHA256SUMS`. The source audit rejects any image or binary that is not listed with a
matching hash, so adding or changing a golden image is always a visible, reviewed change.

To approve a rendering change:

```sh
MP_UI_UPDATE_GOLDEN=1 meson test -C build golden-synthetic
(cd tests/golden && shasum -a 256 *.ppm > SHA256SUMS)   # or sha256sum; lists every golden
```

Then look at the new image before committing it.
