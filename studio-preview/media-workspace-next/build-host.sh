#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
cd "$(dirname "$0")"
mkdir -p build
T=$(mktemp -d "$PWD/build/regression.XXXXXX")
cp -a app core media tests "$T/"
cd "$T"
echo "Running regression in $T"
COMMON=(core/fileio.c core/story.c core/filebrowse.c core/dropmenu.c core/viewport.c core/sheet.c core/chart.c core/geometry.c core/vector_path.c core/raster.c core/flow.c core/render.c core/pdf.c core/history.c core/recipe.c app/document.c app/page.c app/pagefile.c app/render_page.c app/export.c app/changes.c app/office_tools.c app/wizard.c)
FLAGS=(-std=c11 -O2 -Wall -Wextra -Wno-misleading-indentation)
echo "===== HOST SPREADSHEET AND PAGE TESTS ====="
mkdir -p test1 test2 test3 test4
cc "${FLAGS[@]}" -DAR_HOST_TEST "${COMMON[@]}" tests/test_office.c -lm -o test-sheet
./test-sheet test1
cc "${FLAGS[@]}" -DAR_HOST_TEST "${COMMON[@]}" tests/test_page.c -lm -o test-page
./test-page test2
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock -Dmain=office_main -c app/main.c -o main-mock.o
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock "${COMMON[@]}" tests/test_ui.c main-mock.o -lm -o test-ui
(cd test3 && ../test-ui)
cc "${FLAGS[@]}" -DAR_HOST_TEST "${COMMON[@]}" tests/test_studio.c -lm -o test-studio
./test-studio test4
if command -v pdfinfo >/dev/null; then pdfinfo test4/studio.pdf | grep -E "^Pages:|^Page size:|^PDF version:"; fi
echo "===== RESIZABLE VIEWPORT TEST ====="
mkdir -p resize-test
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock "${COMMON[@]}" tests/test_resize.c main-mock.o -lm -o test-resize
(cd resize-test && ../test-resize)
echo "===== BLANK PAGE AND FILE PICKER TEST ====="
mkdir -p blank-test
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock "${COMMON[@]}" tests/test_blank.c main-mock.o -lm -o test-blank
(cd blank-test && ../test-blank)
echo "===== THREE OFFICE WORKSPACES ====="
mkdir -p modes-test mode-ui-test
cc "${FLAGS[@]}" -DAR_HOST_TEST "${COMMON[@]}" tests/test_modes.c -lm -o test-modes
./test-modes modes-test
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock "${COMMON[@]}" tests/test_mode_ui.c main-mock.o -lm -o test-mode-ui
(cd mode-ui-test && ../test-mode-ui)
if command -v pdfinfo >/dev/null; then
    pdfinfo modes-test/word.pdf | grep -E "^Pages:|^Page size:"
    pdfinfo modes-test/sheet.pdf | grep -E "^Pages:|^Page size:"
    python3 - <<'PYTEST'
import re, subprocess
for filename,expected in [('word-a5.pdf',(148*72/25.4,210*72/25.4)),('word-custom.pdf',(180.5*72/25.4,250*72/25.4)),('dtp-legal.pdf',(612,1008))]:
    output=subprocess.check_output(['pdfinfo','modes-test/'+filename],text=True)
    found=re.search(r'Page size:\s+([\d.]+) x ([\d.]+) pts',output)
    assert found and all(abs(float(v)-e)<0.05 for v,e in zip(found.groups(),expected)),output
    print(filename,found.group(0))
PYTEST
fi
echo "===== FOURTH VECTOR WORKSPACE ====="
mkdir -p vector-ui-test
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock "${COMMON[@]}" tests/test_vector_ui.c main-mock.o -lm -o test-vector-ui
(cd vector-ui-test && ../test-vector-ui)
echo "===== DTP TABLE EDITING AND UNSAVED DOCUMENT GUARD ====="
mkdir -p table-guard-test
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock "${COMMON[@]}" tests/test_table_guard.c main-mock.o -lm -o test-table-guard
(cd table-guard-test && ../test-table-guard)
echo "===== WORKSPACE PALETTE AND LAYOUT REGRESSION ====="
mkdir -p palettes-test
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock "${COMMON[@]}" tests/test_palettes.c main-mock.o -lm -o test-palettes
(cd palettes-test && ARDERIUS_RESOURCE_PROFILE=balanced ../test-palettes)
for profile in low high; do
    mkdir "palettes-$profile"
    (cd "palettes-$profile" && ARDERIUS_RESOURCE_PROFILE="$profile" ../test-palettes)
    for file in document.arp worksheet.arp studio.arp document.pdf; do
        cmp "palettes-test/$file" "palettes-$profile/$file"
    done
done
echo "PASS: resource profiles preserve exact native Office ARP and PDF output"
if command -v pdfinfo >/dev/null; then
    pdfinfo palettes-test/document.pdf | grep -E "^Page size: +595\.276 x 419\.528 pts"
fi
echo "===== OFFICE PRODUCTIVITY REGRESSION ====="
mkdir -p pro-test
cc "${FLAGS[@]}" -DAR_HOST_TEST "${COMMON[@]}" tests/test_office_pro.c -lm -o test-office-pro
(cd pro-test && ../test-office-pro)
echo "===== SELECTION AND GROUP ENGINE ====="
mkdir -p group-test
cc "${FLAGS[@]}" -DAR_HOST_TEST "${COMMON[@]}" tests/test_groups.c -lm -o test-groups
(cd group-test && ../test-groups)
mkdir -p group-ui-test
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock "${COMMON[@]}" tests/test_group_ui.c main-mock.o -lm -o test-group-ui
(cd group-ui-test && ../test-group-ui)
echo "===== PRECISION ENGINE AND UI ====="
mkdir -p precision-test precision-ui-test
cc "${FLAGS[@]}" -DAR_HOST_TEST "${COMMON[@]}" tests/test_precision.c -lm -o test-precision
(cd precision-test && ../test-precision)
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock "${COMMON[@]}" tests/test_precision_ui.c main-mock.o -lm -o test-precision-ui
(cd precision-ui-test && ../test-precision-ui)
echo "===== NODE EDITING ENGINE AND UI ====="
mkdir -p node-test node-ui-test
cc "${FLAGS[@]}" -DAR_HOST_TEST "${COMMON[@]}" tests/test_nodes.c -lm -o test-nodes
(cd node-test && ../test-nodes)
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock "${COMMON[@]}" tests/test_node_ui.c main-mock.o -lm -o test-node-ui
(cd node-ui-test && ../test-node-ui)
echo "===== SHARED FILL AND STROKE ====="
mkdir -p paint-test paint-ui-test
cc "${FLAGS[@]}" -DAR_HOST_TEST "${COMMON[@]}" tests/test_paint.c -lm -o test-paint
(cd paint-test && ../test-paint)
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock "${COMMON[@]}" tests/test_paint_ui.c main-mock.o -lm -o test-paint-ui
(cd paint-ui-test && ../test-paint-ui)
echo "===== SHARED FILE SYSTEM REGRESSION ====="
mkdir -p fs-test
cc "${FLAGS[@]}" -DAR_HOST_TEST -DAR_FS_FAULT_TEST core/fileio.c tests/test_fileio.c -o test-fileio
(cd fs-test && ../test-fileio)
echo "===== DAW AND VIDEO: SHARED FILE PICKER / STREAM ====="
MEDIA=(media/core/timeline.c media/core/media.c media/core/framefx.c media/core/analysis.c media/core/kit.c media/core/midi.c media/core/synth.c media/core/song.c media/core/session.c core/history.c core/geometry.c core/raster.c core/fileio.c core/filebrowse.c core/timeview.c)
mkdir -p media-test
cc "${FLAGS[@]}" -DAR_HOST_TEST "${MEDIA[@]}" media/tests/test_media.c -lm -o test-media
(cd media-test && ../test-media)
for mode in 0 1; do
    cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock -DAR_VIDEO_APP=$mode -Dmain=media_main -c media/app/main.c -o "media-main-$mode.o"
    cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock -DAR_VIDEO_APP=$mode "${MEDIA[@]}" media/tests/test_ui.c "media-main-$mode.o" -lm -o "test-media-ui-$mode"
    (cd media-test && "../test-media-ui-$mode")
done
if command -v ffmpeg >/dev/null; then
    ffmpeg -v error -i media-test/video.avi -f null -
    echo "PASS: FFmpeg decodes shared-file-engine AVI streams"
fi

echo "===== MIDI ARRANGER AND PIANO ROLL ====="
mkdir -p song-test midi-ui-test
cc "${FLAGS[@]}" -DAR_HOST_TEST "${MEDIA[@]}" media/tests/test_song.c -lm -o test-song
(cd song-test && ../test-song)
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock "${MEDIA[@]}" media/tests/test_midi_ui.c media-main-0.o -lm -o test-midi-ui
(cd midi-ui-test && ../test-midi-ui)
echo "PASS: all Office, FileIO, audio, video and MIDI host regressions. Native QEMU pending."
echo "===== MEDIA KIT 0.02 ====="
cc "${FLAGS[@]}" -DAR_HOST_TEST "${MEDIA[@]}" media/tests/test_kit.c -lm -o test-kit
(cd media-test && ../test-kit)
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock -Dmain=kit_main -c media/app/kit_main.c -o kit-main.o
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock "${MEDIA[@]}" media/tests/test_kit_ui.c kit-main.o -lm -o test-kit-ui
(cd media-test && ../test-kit-ui)
cc "${FLAGS[@]}" -DAR_HOST_TEST "${MEDIA[@]}" media/app/kit_cli.c -lm -o ardmedia
(cd media-test && ../ardmedia info test.arv && ../ardmedia scan test.wav && ../ardmedia cut test.wav cli-cut.wav 0 4800 && ../ardmedia gray test.arv cli-gray.avi 0 4800 && ../ardmedia midi-wav kit.mid cli-midi.wav)
if command -v ffmpeg >/dev/null; then
 for f in kit-fx.avi ui-kit.avi cli-gray.avi;do ffmpeg -v error -i "media-test/$f" -f null -;done
 echo "PASS: FFmpeg decodes filtered Media Kit AVI exports"
fi
echo "PASS: shared Media Kit / DAW / Video host tests"
echo "===== UNIFIED MEDIA WORKSPACE ====="
cc "${FLAGS[@]}" -DAR_HOST_TEST "${MEDIA[@]}" media/tests/test_session.c -lm -o test-session
(cd media-test && ../test-session)
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock -DAR_UNIFIED=1 -Dmain=media_main -c media/app/main.c -o session-main.o
cc "${FLAGS[@]}" -DAR_HOST_TEST -Itests/mock "${MEDIA[@]}" media/tests/test_session_ui.c session-main.o -lm -o test-session-ui
(cd media-test && ../test-session-ui)
if command -v ffmpeg >/dev/null; then
 for f in combined.avi ui-session.avi;do ffmpeg -v error -i "media-test/$f" -f null -;done
 echo "PASS: unified mixed-session AVI decode"
fi
