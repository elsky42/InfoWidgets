#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
out="${TMPDIR:-/tmp}/infowidgets-tests"

toml_include=""
for candidate in "$root"/build-*/vcpkg_installed/*/include; do
    if [[ -f "$candidate/toml++/toml.hpp" ]]; then
        toml_include="$candidate"
        break
    fi
done

if [[ -z "$toml_include" ]]; then
    echo "Could not find toml++ headers under $root/build-*/vcpkg_installed/*/include" >&2
    echo "Configure the project once first so vcpkg fetches dependencies." >&2
    exit 1
fi

mkdir -p "$out"

names=()
jobs=()

build_and_run() {
    local name="$1"
    shift
    {
        g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -g \
            -I "$root/include" -isystem "$toml_include" \
            "$root/tests/${name}.cpp" \
            "$root/src/WidgetContainer.cpp" \
            "$root/src/ContainerTree.cpp" \
            "$root/src/WidgetGeometry.cpp" \
            "$@" \
            -o "$out/$name" && "$out/$name"
    } >"$out/$name.log" 2>&1 &
    names+=("$name")
    jobs+=("$!")
}

build_and_run WidgetContainerTests
build_and_run ContainerTreeTests
build_and_run WidgetGeometryTests
build_and_run WidgetCatalogTests "$root/src/WidgetCatalog.cpp"
build_and_run OutlineStyleTests "$root/src/OutlineStyle.cpp"
build_and_run SummonSlotsTests "$root/src/SummonSlots.cpp"
build_and_run ContainerExportTests "$root/src/ContainerExport.cpp" "$root/src/SafeFile.cpp"

vcpkg_root="${VCPKG_ROOT:-}"
if [[ -z "$vcpkg_root" ]]; then
    vcpkg_root="$(sed -n 's/^Z_VCPKG_ROOT_DIR:[A-Z]*=//p' "$root"/build-*/CMakeCache.txt | head -n 1)"
fi

yoga_source=""
for candidate in "$vcpkg_root"/buildtrees/yoga/src/*/; do
    if [[ -f "$candidate/yoga/Yoga.h" ]]; then
        yoga_source="${candidate%/}"
        break
    fi
done

if [[ -z "$yoga_source" ]]; then
    echo "Could not find the yoga sources under $vcpkg_root/buildtrees/yoga/src" >&2
    echo "Set VCPKG_ROOT to the vcpkg that built the project's dependencies." >&2
    exit 1
fi

yoga_library="$out/libyoga-$(basename "$yoga_source").a"
if [[ ! -f "$yoga_library" ]]; then
    yoga_objects="$(mktemp -d "$out/yoga.XXXXXX")"
    (cd "$yoga_objects" && find "$yoga_source/yoga" -name '*.cpp' -print0 |
        xargs -0 -n 1 -P "$(nproc)" g++ -std=c++20 -O1 -w -I "$yoga_source" -c)
    ar rcs "$yoga_library" "$yoga_objects"/*.o
    rm -r "$yoga_objects"
fi

build_and_run LayoutEngineTests "$root/src/LayoutEngine.cpp" -isystem "$yoga_source" "$yoga_library"

status=0
for i in "${!jobs[@]}"; do
    wait "${jobs[$i]}" || status=1
    echo "--- ${names[$i]} ---"
    cat "$out/${names[$i]}.log"
    echo
done
exit "$status"
