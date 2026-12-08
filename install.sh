#!/bin/bash
set -euo pipefail

# Azora Language Installer
#
# Two modes of operation:
#   1. From source  - run from the git repository (build.sh present): builds the
#                     compiler with clang++ and make, then installs it
#   2. From archive - run from an extracted distribution (bin/azora present)
#
# AZORA_HOME picks the install prefix (default ~/.azoralang) and
# AZORA_BIN_LINK_DIR where the `azora` link goes (default /usr/local/bin).

INSTALL_DIR="${AZORA_HOME:-$HOME/.azoralang}"
BIN_LINK_DIR="${AZORA_BIN_LINK_DIR:-/usr/local/bin}"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

echo ""
echo "  Azora Language Installer"
echo "  ========================"
echo ""

# ---------------------------------------------------------------------------
# Detect mode
# ---------------------------------------------------------------------------
if [ -f "$SCRIPT_DIR/build.sh" ] && [ -f "$SCRIPT_DIR/Makefile" ]; then
    MODE="source"
    echo "  Mode:    Build from source"
elif [ -x "$SCRIPT_DIR/bin/azora" ]; then
    MODE="archive"
    echo "  Mode:    Install from distribution archive"
else
    echo "  Error: Cannot determine installation mode."
    echo ""
    echo "  Run this script from either:"
    echo "    - The azora-lang git repository  (contains build.sh)"
    echo "    - An extracted release archive    (contains bin/azora)"
    exit 1
fi

echo "  Target:  $INSTALL_DIR"
echo ""

if [ "$(uname -s)" != "Darwin" ]; then
    echo "  Note: the compiler is built and tested on macOS; other systems are untested."
fi

# ---------------------------------------------------------------------------
# Build from source (if applicable)
# ---------------------------------------------------------------------------
if [ "$MODE" = "source" ]; then
    if [ ! -x /usr/bin/clang++ ] || [ ! -x /usr/bin/make ]; then
        echo "  Error: building Azora needs /usr/bin/clang++ and /usr/bin/make."
        echo "  On macOS, install the command-line tools with: xcode-select --install"
        exit 1
    fi
    echo "  Building Azora (this takes a few minutes the first time)..."
    "$SCRIPT_DIR/build.sh" release > /dev/null
    COMPILER="$SCRIPT_DIR/build/release/azora"
else
    COMPILER="$SCRIPT_DIR/bin/azora"
fi

# ---------------------------------------------------------------------------
# Replace what a previous installation put here (and the files an older
# one left behind); anything else in the prefix stays
# ---------------------------------------------------------------------------
mkdir -p "$INSTALL_DIR"
rm -rf "$INSTALL_DIR/bin" "$INSTALL_DIR/libexec" "$INSTALL_DIR/lib" "$INSTALL_DIR/Internal" \
    "$INSTALL_DIR/std" "$INSTALL_DIR/package.azon" "$INSTALL_DIR/VERSION"
mkdir -p "$INSTALL_DIR/bin" "$INSTALL_DIR/libexec"

echo "  Installing the compiler..."
cp "$COMPILER" "$INSTALL_DIR/libexec/azora"
chmod +x "$INSTALL_DIR/libexec/azora"

# ---------------------------------------------------------------------------
# Install the standard library
#
# The compiler carries a copy of the standard library, and reads the one in
# $AZORA_HOME/std instead when it is there, so the installed sources can be
# read and patched without a rebuild. Internal/Std is the copy the IDE plugin
# indexes for completion and navigation.
# ---------------------------------------------------------------------------
if [ -d "$SCRIPT_DIR/std" ]; then
    STD_SRC="$SCRIPT_DIR/std"
else
    echo "  Error: no std/ tree to install beside $SCRIPT_DIR."
    exit 1
fi
if [ ! -f "$SCRIPT_DIR/package.azon" ]; then
    echo "  Error: package.azon is missing; the standard library package has no metadata."
    exit 1
fi
echo "  Installing standard library sources..."
cp -R "$STD_SRC" "$INSTALL_DIR/std"
cp "$SCRIPT_DIR/package.azon" "$INSTALL_DIR/package.azon"
mkdir -p "$INSTALL_DIR/Internal"
cp -R "$STD_SRC" "$INSTALL_DIR/Internal/Std"
cp "$SCRIPT_DIR/package.azon" "$INSTALL_DIR/Internal/package.azon"
rm -rf "$INSTALL_DIR/std/docs/node_modules" "$INSTALL_DIR/std/docs/dist" "$INSTALL_DIR/std/.idea" \
    "$INSTALL_DIR/Internal/Std/docs/node_modules" "$INSTALL_DIR/Internal/Std/docs/dist" "$INSTALL_DIR/Internal/Std/.idea" 2>/dev/null || true

# ---------------------------------------------------------------------------
# The `azora` command: the compiler, told where its installation is
# ---------------------------------------------------------------------------
cat > "$INSTALL_DIR/bin/azora" << WRAPPER
#!/bin/sh
AZORA_HOME="\${AZORA_HOME:-$INSTALL_DIR}"
export AZORA_HOME
exec "\$AZORA_HOME/libexec/azora" "\$@"
WRAPPER
chmod +x "$INSTALL_DIR/bin/azora"

VERSION=$("$INSTALL_DIR/bin/azora" version | head -1)
echo "$VERSION" > "$INSTALL_DIR/VERSION"

# ---------------------------------------------------------------------------
# Link into PATH
# ---------------------------------------------------------------------------
link() {
    if [ -w "$BIN_LINK_DIR" ]; then "$@"; else sudo "$@"; fi
}
if [ -d "$BIN_LINK_DIR" ]; then
    # A link that already points here is left alone, so a reinstall needs no sudo.
    if [ -L "$BIN_LINK_DIR/azora" ] && [ "$(readlink "$BIN_LINK_DIR/azora")" = "$INSTALL_DIR/bin/azora" ]; then
        echo "  azora is already linked from $BIN_LINK_DIR"
    else
        echo "  Linking azora into $BIN_LINK_DIR..."
        link ln -sf "$INSTALL_DIR/bin/azora" "$BIN_LINK_DIR/azora"
    fi
    # An older installation also linked an `azora-build` command, which is gone.
    if [ -L "$BIN_LINK_DIR/azora-build" ] && [ "$(readlink "$BIN_LINK_DIR/azora-build")" = "$INSTALL_DIR/bin/azora-build" ]; then
        link rm -f "$BIN_LINK_DIR/azora-build" ||
            echo "  Could not remove the old link $BIN_LINK_DIR/azora-build; remove it with: sudo rm $BIN_LINK_DIR/azora-build"
    fi
else
    echo ""
    echo "  Note: $BIN_LINK_DIR does not exist."
    echo "  Add Azora to your PATH manually:"
    echo ""
    echo "    export PATH=\"$INSTALL_DIR/bin:\$PATH\""
    echo ""
    echo "  Add that line to ~/.bashrc, ~/.zshrc, or ~/.profile."
fi

# ---------------------------------------------------------------------------
# Summary
# ---------------------------------------------------------------------------
echo ""
echo "  Installation complete!"
echo ""
echo "  Version:       $VERSION"
echo "  azora          $INSTALL_DIR/bin/azora"
echo "  std/           $INSTALL_DIR/std/"
echo ""
echo "  Get started:"
echo "    azora version"
echo "    azora run hello.az"
echo ""
