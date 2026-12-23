# Set up the environment for McDst. Use it with "source" (bash or zsh):
#   source /path/to/McDst/mcdst_environment.sh

# The directory of this file
export MCDST="$(cd "$(dirname "${BASH_SOURCE:-$0}")" && pwd)"

# Programs and libraries: CMake puts them in build/, the Makefile in the
# main directory and in converters/
export PATH="${MCDST}/build:${MCDST}/converters:${PATH}"
export LD_LIBRARY_PATH="${MCDST}/build:${MCDST}:${LD_LIBRARY_PATH}"
export DYLD_LIBRARY_PATH="${MCDST}/build:${MCDST}:${DYLD_LIBRARY_PATH}"
# Headers, used by ROOT when it reads McDst classes
export ROOT_INCLUDE_PATH="${MCDST}/include:${ROOT_INCLUDE_PATH}"

echo MCDST = "$MCDST"
