#!/bin/sh
# Build inputstream.sabr natively on a Vero (or any Linux box with Kodi's development files) over ssh.
#
#   VERO      ssh target of the device (user@host), required
#   VERO_KEY  ssh key for it (default ~/.ssh/id_rsa)
#   argv      optional "install": also copy the built add-on into the device's ~/.kodi/addons
#
# Copies the working tree (tracked and new files, not ignored ones) to ~/inputstream.sabr/src on the device,
# configures it with Ninja against the device's Kodi, builds, runs the unit tests when there are any, and
# installs the packaged add-on into ~/inputstream.sabr/install. Kodi needs restarting to load a new library.
set -e
: "${VERO:?set VERO to the device's ssh target, e.g. osmc@<address>}"
KEY="${VERO_KEY:-$HOME/.ssh/id_rsa}"
REMOTE='~/inputstream.sabr'

on_device() {
  ssh -i "$KEY" "$VERO" "$@"
}

copy_sources() {
  git ls-files -z --cached --others --exclude-standard | tar --null -T - -cf - |
    on_device "rm -rf $REMOTE/src && mkdir -p $REMOTE/src && tar -xf - -C $REMOTE/src"
}

configure() {
  on_device "cmake -S $REMOTE/src -B $REMOTE/build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DKodi_DIR=/usr/lib/kodi/cmake -DPACKAGE_ZIP=ON -DBUILD_TESTING=ON \
    -DCMAKE_INSTALL_PREFIX=$REMOTE/install >/dev/null"
}

build() {
  on_device "nice ninja -C $REMOTE/build"
}

run_tests() {
  on_device "cd $REMOTE/build && if [ -f CTestTestfile.cmake ]; then ctest --output-on-failure; fi"
}

package() {
  on_device "rm -rf $REMOTE/install && ninja -C $REMOTE/build install >/dev/null"
}

install_into_kodi() {
  on_device "rm -rf ~/.kodi/addons/inputstream.sabr && cp -r $REMOTE/install/inputstream.sabr ~/.kodi/addons/"
}

cd "$(dirname "$0")/.."
copy_sources
configure
build
run_tests
package
if [ "$1" = install ]; then
  install_into_kodi
fi
echo "built: $REMOTE/install/inputstream.sabr"
