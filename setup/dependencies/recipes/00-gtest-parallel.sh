#!/bin/bash

set -euo pipefail

: "${gtest_parallel_repository:=https://github.com/google/gtest-parallel.git/}"
: "${gtest_parallel_version:=cd488bdedc1d2cffb98201a17afc1b298b0b90f1}"
package_revision=1
package_version="$gtest_parallel_version"-"$package_revision"
build_type=release

! bim-install-package \
  gtest-parallel "$package_version" "$build_type" 2>/dev/null \
    || exit 0

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")"; pwd)"

# shellcheck source=SCRIPTDIR/set-package-vars.sh
. "$script_dir"/set-package-vars.sh gtest-parallel "$build_type"

bim-git-clone-repository \
    "$gtest_parallel_repository" "$gtest_parallel_version" "$source_dir"

mkdir --parents "$install_dir"/bin
cp "$source_dir"/gtest-parallel \
   "$source_dir"/gtest_parallel.py \
   "$install_dir"/bin/

bim-package-and-install \
    "$install_dir" gtest-parallel "$package_version" "$build_type"
