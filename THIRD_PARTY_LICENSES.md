# Third-party components — Linux64

The Apache-2.0 grant applies to original Arderius work as described in
LICENSE-SCOPE.md, not to independent dependencies. The current Linux build
uses distribution-installed libraries and host tools instead of bundling
their source or binaries under the Arderius license.

| Component | Use | Upstream license / reference |
| --- | --- | --- |
| X.Org libX11 and X11 headers | Native window system and input | MIT/X11-style notices; see the exact distribution package and upstream [COPYING](https://gitlab.freedesktop.org/xorg/lib/libx11/-/blob/master/COPYING) |
| Cairo | Dynamically linked 2D graphics | LGPL-2.1 or MPL-1.1; [upstream](https://www.cairographics.org/) |
| FreeType | System font rendering through Cairo | FreeType License (FTL) or GPL-2.0; [upstream](https://freetype.org/license) |
| Fontconfig | System font discovery through Cairo | Permissive upstream notices; [upstream COPYING](https://gitlab.freedesktop.org/fontconfig/fontconfig/-/blob/main/COPYING) |
| GNU C Library (glibc) | System C runtime on supported distributions | Primarily LGPL-2.1-or-later; package-specific notices apply; [upstream](https://www.gnu.org/software/libc/) |
| SQLite | System database library used by the IDE/Wizard integration | Upstream core is dedicated to the public domain; distribution packaging and extensions may differ; [upstream](https://www.sqlite.org/copyright.html) |
| Lua | Linux64 shared Lua 5.5 runtime (5.5.1 verified source fallback); explicitly selectable 5.4 compatibility; existing portable runtime | MIT; [upstream license and attribution](https://www.lua.org/license.html) |
| LAPACK and system BLAS | Optional on-demand Linux64 dense matrix factorization/solve | [Reference LAPACK modified BSD](https://www.netlib.org/lapack/); installed BLAS implementation has its own distributor notices |
| GdkPixbuf | Optional Linux64 PNG/JPEG decoder (loaded at runtime); no GTK widget dependency | See [upstream project](https://gitlab.gnome.org/GNOME/gdk-pixbuf) and exact distributor notices |
| Enchant 2 and installed spelling providers/dictionaries | Optional on-demand word checking and suggestions | Independent engine, providers and dictionary licenses; see [Enchant](https://abiword.github.io/enchant/) and distributor notices |
| Pango, GLib and HarfBuzz | Optional on-demand shared Linux64 text shaping, layout and PDF font services | See upstream [Pango](https://gitlab.gnome.org/GNOME/pango), [GLib](https://gitlab.gnome.org/GNOME/glib), [HarfBuzz](https://harfbuzz.github.io/) and installed distributor notices |
| DejaVu or other system fonts | Font selection/rendering | Individual font licenses; [DejaVu project](https://dejavu-fonts.github.io/License.html) |

Optional terminal frontend: [Magiblot Turbo Vision](https://github.com/magiblot/tvision)
is fetched at the pinned upstream commit documented in TVISION.md, and linked
only into a separate locally built executable, with system ncursesw. Upstream
source preserves its own copyright and third-party notices; it is not relicensed
under Arderius' Apache license. Before binary redistribution, review upstream
and inherited Borland third-party license terms and include required notices
and source obligations. No Tvision source or binary is bundled here.

GCC/binutils, Free Pascal, Python, FFmpeg, eSpeak NG, Xvfb, xdotool and
Poppler utilities are independent build/test/external tools in the current
workflow. Invoking them as separately installed executables does not
relicense them. Consult the actual distributor's notices, license terms,
and any applicable runtime/linking exceptions if their components or
generated code are redistributed. The KolibriOS SDK and native OS libraries
are separate from the Linux64 compatibility adapter; do not substitute
Apache-2.0 for their existing terms.

## Distribution checklist

- Include LICENSE, NOTICE, LICENSE-SCOPE.md and this inventory with the
  original Arderius source and binary releases.
- Prefer distribution-provided dynamic libraries rather than vendoring
  copies. Identify the exact runtime packages and versions used by any
  packaged build.
- For each bundled library, font, dependency, or external asset, preserve
  required copyright notices, full license texts and applicable source,
  relinking or redistribution obligations. Do not copy this summary in
  place of required third-party notices.
- Exclude unsupported proof-of-concept assets, toolchain archives, ISO and
  disk images, user documents, non-redistributable fonts or media, and
  materials of unknown provenance until separately cleared.
- Recheck licenses before new spell-check, shaping, audio/device, codec,
  image I/O, import/export or other libraries are bundled.

This inventory is based on the actively inspected source/build references,
not a completed dependency/SBOM audit of every historical snapshot or a
certification of third-party license compliance. Re-audit each release.


### Optional VST3 SDK (Linux native plug-in probe and isolated effect worker)

The separately built VST3 factory probe and VST3 worker use the installed official VST3 SDK
3.8 or newer under its MIT license. The SDK is not vendored or required by the
normal DAW build. The optional build retains the SDK's license notice beside
the probe. Each third-party plug-in has its own license and is not distributed
by Arderius.

Upstream: https://github.com/steinbergmedia/vst3sdk
