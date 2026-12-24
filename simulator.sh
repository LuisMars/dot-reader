#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export DOT_TYPING_STATE="${DOT_TYPING_STATE:-$PWD/build-sim}"
lv=managed_components/lvgl__lvgl
fonts=managed_components/kodediy__kui/fonts/src
if [[ ! -f $lv/lvgl.h || ! -f $fonts/kui_font_title.c ]]; then
    echo "Fetch the app's dependencies with idf.py reconfigure first." >&2
    exit 1
fi
for tool in cmake ninja; do
    if ! command -v "$tool" >/dev/null; then
        for exe in "$HOME"/.espressif/tools/"$tool"/*/{bin/,}"$tool"; do
            if [[ -x "$exe" ]]; then export PATH="$(dirname "$exe"):$PATH"; break; fi
        done
    fi
done
keyboard=build-sim/keyboard/dot_keyboard
settings="$keyboard/source/examples/settings"
kui=managed_components/kodediy__kui/multitap
python3 tools/keyboard.py --simulator --output build-sim/keyboard
cmake -P tools/wuffs.cmake
flags=(-DLV_CONF_SKIP=1 -DLV_FONT_MONTSERRAT_18=1 -DLV_FONT_MONTSERRAT_24=1
       -DLV_FONT_MONTSERRAT_32=1 -DLV_FONT_MONTSERRAT_48=1 -DLV_MEM_SIZE=524288)
cmake -G Ninja -S "$lv" -B build-sim/lv -DLV_CONF_SKIP=ON -DCONFIG_LV_BUILD_DEMOS=OFF \
    -DCONFIG_LV_BUILD_EXAMPLES=OFF -DCONFIG_LV_USE_THORVG_INTERNAL=OFF \
    -DCONFIG_LV_USE_THORVG=OFF -DLV_BUILD_INSTALL=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
    "-DCMAKE_C_FLAGS=${flags[*]}"
cmake --build build-sim/lv --parallel 3
common=(-g -O1 -Wall -Wextra -Werror -I main)
for source in "$kui/src/kui_multitap.c" main/ui.c "$settings"/{typing,sim_store}.c "$keyboard/pack_store.c" main/reader_fonts.c main/library.c sim/device.c "$fonts"/kui_font_{title,digits_34,name,digits_28,caption,digits_22}.c; do
    cc -std=c11 -fPIC "${common[@]}" -I "$keyboard/include" -I "$settings" -I "$keyboard/source/tests/mock" -I "$kui/include" -I "$lv" "${flags[@]}" -c "$source" -o "build-sim/$(basename "$source").o"
done
cc -std=c11 -fPIC -Os -Wall -I main -I .deps -c main/picture.c -o build-sim/picture.c.o
cxx=(-std=c++17 "${common[@]}" main/page.cpp main/HtmlArticleExtractor.cpp)
g++ -shared -fPIC "${cxx[@]}" build-sim/*.c.o "$keyboard/lib/linux-x86_64/libdot_keyboard.a" build-sim/lv/liblvgl.a -lcrypto -lm -o build-sim/device.so
if [[ ${1:-} == --test ]]; then
    g++ "${cxx[@]}" sim/test.cpp -o build-sim/test
    build-sim/test
fi
python3 sim/desktop.py "$@"
