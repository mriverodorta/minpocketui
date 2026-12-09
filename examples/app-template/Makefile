# SPDX-License-Identifier: LGPL-2.1-only
# The app template. Three targets:
#   make preview   the screen on this computer, with simulated buttons (needs minpocketui installed here:
#                  pkg-config minpocket-ui); writes build/*.ppm
#   make app       the device binary, cross-built with an AArch64 musl compiler against the MinPocket SDK
#                  (MINPOCKET_SDK: the exported SDK, with include/ and lib/) and minpocketui built for the device
#                  (UI2_PREFIX: its install prefix, with include/ and lib/libminpocket-ui.so.2)
#   make package   build/Template.app, the ZIP the MinPocket installer takes: manifest.json and app at its root
# Example: make package CC=aarch64-linux-musl-gcc MINPOCKET_SDK=$HOME/minpocket-sdk UI2_PREFIX=$HOME/ui2-musl
CC ?= aarch64-linux-musl-gcc
HOST_CC ?= cc
PKG_CONFIG ?= pkg-config
PYTHON ?= python3
MINPOCKET_SDK ?= $(HOME)/minpocket-sdk
UI2_PREFIX ?= $(HOME)/ui2-musl
OUT ?= build
CFLAGS ?= -O2
WARN := -std=c11 -Wall -Wextra -Werror

.PHONY: preview app package clean
preview: $(OUT)/preview
	$(OUT)/preview $(OUT)
app: $(OUT)/app
package: $(OUT)/Template.app

$(OUT):
	mkdir -p $@
$(OUT)/preview: preview.c view.c view.h | $(OUT)
	$(HOST_CC) $(CFLAGS) $(WARN) $$($(PKG_CONFIG) --cflags minpocket-ui) preview.c view.c \
		$$($(PKG_CONFIG) --libs minpocket-ui) -o $@
# The UI 2 library is linked by its file name: the app needs exactly libminpocket-ui.so.2.
$(OUT)/app: app.c view.c view.h | $(OUT)
	$(CC) $(CFLAGS) $(WARN) -I$(MINPOCKET_SDK)/include -I$(UI2_PREFIX)/include app.c view.c \
		-L$(MINPOCKET_SDK)/lib -L$(UI2_PREFIX)/lib -lminpocket-ui2-host -lminpocket -l:libminpocket-ui.so.2 -o $@
$(OUT)/Template.app: $(OUT)/app manifest.json
	$(PYTHON) -c 'import sys,zipfile;z=zipfile.ZipFile(sys.argv[1],"w",zipfile.ZIP_DEFLATED);\
	[z.writestr(zipfile.ZipInfo(n),open(p,"rb").read()) for n,p in (("manifest.json",sys.argv[2]),)];\
	i=zipfile.ZipInfo("app");i.external_attr=0o100755<<16;i.compress_type=zipfile.ZIP_DEFLATED;\
	z.writestr(i,open(sys.argv[3],"rb").read());z.close()' $@ manifest.json $(OUT)/app
clean:
	rm -rf $(OUT)
