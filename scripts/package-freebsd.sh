#!/bin/sh
# Bundle the application, Qt plugins and non-base shared libraries for FreeBSD.
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD_DIR=${BUILD_DIR:-"$ROOT_DIR/build/freebsd"}
OUTPUT_DIR=${OUTPUT_DIR:-"$ROOT_DIR/dist"}
APP_BINARY="$BUILD_DIR/GoldSrcSpriteStudio"

if [ ! -x "$APP_BINARY" ]; then
    echo "Application binary not found: $APP_BINARY" >&2
    exit 1
fi

case "$(uname -m)" in
    amd64|x86_64) ARCH=x86_64 ;;
    arm64|aarch64) ARCH=aarch64 ;;
    *) echo "Unsupported FreeBSD architecture: $(uname -m)" >&2; exit 1 ;;
esac

QT_PATHS=$(command -v qtpaths6 || command -v qtpaths || true)
if [ -z "$QT_PATHS" ] && [ -x /usr/local/lib/qt6/bin/qtpaths6 ]; then
    QT_PATHS=/usr/local/lib/qt6/bin/qtpaths6
fi
if [ -z "$QT_PATHS" ]; then
    echo "qtpaths6 was not found. Install the Qt 6 base package." >&2
    exit 1
fi
QT_PLUGINS=$($QT_PATHS --query QT_INSTALL_PLUGINS)
if [ ! -d "$QT_PLUGINS/platforms" ]; then
    echo "Qt platform plugins were not found in: $QT_PLUGINS" >&2
    exit 1
fi

APP_NAME=GoldSrcSpriteStudio
STAGE="$OUTPUT_DIR/GoldSrcSpriteStudio-freebsd-$ARCH"
ARCHIVE="$OUTPUT_DIR/GoldSrcSpriteStudio-freebsd-$ARCH.tar.gz"
WORK_DIR=$(mktemp -d "${TMPDIR:-/tmp}/gss-package.XXXXXX")
QUEUE="$WORK_DIR/queue"
SEEN="$WORK_DIR/seen"
DEPS="$WORK_DIR/deps"

cleanup() {
    rm -rf "$WORK_DIR"
}
trap cleanup EXIT HUP INT TERM

rm -rf "$STAGE"
mkdir -p "$STAGE/bin" "$STAGE/lib" "$STAGE/plugins" "$OUTPUT_DIR"
cp "$APP_BINARY" "$STAGE/bin/$APP_NAME"
cp -R -L "$QT_PLUGINS"/. "$STAGE/plugins/"
cp "$ROOT_DIR/README.md" "$ROOT_DIR/THIRD_PARTY_NOTICES.md" "$STAGE/"

# Qt plugins are loaded dynamically and are not necessarily visible from the
# executable's DT_NEEDED entries. Scan the executable and every bundled plugin.
printf '%s\n' "$STAGE/bin/$APP_NAME" > "$QUEUE"
find -L "$STAGE/plugins" -type f -name '*.so*' -print >> "$QUEUE"
: > "$SEEN"

while [ -s "$QUEUE" ]; do
    current=$(sed -n '1p' "$QUEUE")
    sed '1d' "$QUEUE" > "$QUEUE.next"
    mv "$QUEUE.next" "$QUEUE"

    [ -f "$current" ] || continue
    if grep -Fqx "$current" "$SEEN"; then
        continue
    fi
    printf '%s\n' "$current" >> "$SEEN"

    # FreeBSD ldd prints resolved dependencies as "name => /path (address)".
    # Only /usr/local libraries are bundled; /lib and /usr/lib belong to the
    # FreeBSD base system and must remain provided by the target OS.
    ldd "$current" 2>/dev/null | awk '
        {
            line = $0
            if (index(line, "=>")) {
                sub(/^.*=>[[:space:]]*/, "", line)
            } else {
                sub(/^[[:space:]]*/, "", line)
            }
            sub(/[[:space:]].*$/, "", line)
            if (line ~ /^\/usr\/local\//) print line
        }
    ' > "$DEPS"

    while IFS= read -r dependency; do
        [ -f "$dependency" ] || continue
        library_name=${dependency##*/}
        bundled_library="$STAGE/lib/$library_name"
        if [ ! -f "$bundled_library" ]; then
            cp -L "$dependency" "$bundled_library"
            printf '%s\n' "$bundled_library" >> "$QUEUE"
        fi
    done < "$DEPS"
done

cat > "$STAGE/GoldSrcSpriteStudio" <<'LAUNCHER'
#!/bin/sh
set -eu
APP_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export LD_LIBRARY_PATH="$APP_DIR/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$APP_DIR/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="$APP_DIR/plugins/platforms"
exec "$APP_DIR/bin/GoldSrcSpriteStudio" "$@"
LAUNCHER
chmod +x "$STAGE/GoldSrcSpriteStudio"

cat > "$STAGE/README-FreeBSD.txt" <<'README'
GoldSrc Sprite Studio for FreeBSD

Run ./GoldSrcSpriteStudio from this directory.

This archive includes the application, Qt 6 libraries, Qt plugins and the
non-base shared libraries required by those components. It is built on
FreeBSD 14 and is intended for FreeBSD 14 or newer on the matching CPU
architecture.

The FreeBSD base system, a working graphical session (X11 or Wayland/XWayland)
and a compatible graphics driver are still required. These operating-system
components and GPU-specific drivers are not distributed with the application.
README

# Fail the packaging job if any bundled executable, plugin or library still
# has an unresolved non-base dependency.
find -L "$STAGE/bin" "$STAGE/plugins" "$STAGE/lib" -type f \( -perm -111 -o -name '*.so*' \) -print > "$WORK_DIR/check-files"
while IFS= read -r file; do
    missing=$(LD_LIBRARY_PATH="$STAGE/lib" ldd "$file" 2>/dev/null | grep 'not found' || true)
    if [ -n "$missing" ]; then
        echo "Unresolved runtime dependencies in $file:" >&2
        echo "$missing" >&2
        exit 1
    fi
done < "$WORK_DIR/check-files"

rm -f "$ARCHIVE"
tar -czf "$ARCHIVE" -C "$OUTPUT_DIR" "$(basename "$STAGE")"
echo "Created $ARCHIVE"
