#!/bin/bash

# Disable info message about not following sourced scripts.
# shellcheck disable=SC1091

set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")"; pwd)"
backroom="$script_dir/.backroom"
host_prefix="$backroom"/host
python_virtual_environment_path="$host_prefix"/python
build_type=release
incremental_build=0
optimized_debug=0
target_platform=linux
tag=
build_steps=()
all_build_steps=(dependencies configure build test)
foss_only=0
product_mode=0
targets=()

export bim_host_prefix="$host_prefix"
export PATH="$script_dir/setup/bin/:$PATH"

custom_cflags="-fvisibility=hidden -fno-omit-frame-pointer"
custom_cflags+=" -fmacro-prefix-map=$script_dir/=./"

export CFLAGS="$custom_cflags ${CFLAGS:-}"
export CXXFLAGS="$custom_cflags ${CXXFLAGS:-}"

export CMAKE_GENERATOR="${CMAKE_GENERATOR:-Ninja}"

check_host_dependency()
{
    if command -v "$1" > /dev/null
    then
        return
    fi

    echo -e "\033[1;31mThe program '$1' is required. Aborting\033[0;0m"
    return 1
}

usage()
{
    cat <<EOF
Usage: $0 OPTIONS

Where OPTIONS is
  --build-type T
     Build for this configuration (debug, release, asan, tsan).
  --build-steps G…
     The build steps to execute (dependencies, configure, build,
     test). The order does not matter. By default, all steps are
     executed.
  --foss-only
     Build with free and open source libraries only (i.e. disable the
     shop in the Android build).
  --help, -h
     Display this message and exit.
  --incremental
     Do an incremental build, i.e. disable the unity build. This is
     useful if you need your build to take longer than necessary.
  --optimized-debug
     If --build-type is 'debug', then enable compiler optimizations
     with -Og.
  --product
     Do not build the developer's tools.
  --target-platform P
     Build for platform P (either linux or android).
  --targets T…
     List of targets to build.
  --tag T
     Use this tag to name the build folder, as in build/linux/T. The
     default is to use the build type as the tag.
EOF
}

build_step_is_enabled()
{
    (( ${#build_steps[@]} == 0 )) \
        || ( printf '%s\n' "${build_steps[@]}" | grep --quiet "^$1\$" )
}

if printf '%s\n' "$@" | grep --quiet '^\(--help\|-h\)$'
then
    usage
    exit
fi

while (("$#" != 0))
do
    arg="$1"
    shift

    case "$arg" in
        --build-steps)
            if (( $# == 0 ))
            then
                echo "Missing value for --build-steps." >&2
                exit 1
            fi

            while (( $# != 0 )) && [[ "$1" != --* ]]
            do
                if ! printf '%s\n' "${all_build_steps[@]}" \
                        | grep --quiet "^$1\$"
                then
                    echo "Unknown build step '$1'." >&2
                    exit 1
                fi

                build_steps+=("$1")
                shift
            done
            ;;
        --build-type)
            if (( $# == 0 ))
            then
                echo "Missing value for --build-type." >&2
                exit 1
            fi

            build_type="$1"
            shift
            ;;
        --foss-only)
            foss_only=1
            ;;
        --incremental)
            incremental_build=1
            ;;
        --optimized-debug)
            optimized_debug=1
            ;;
        --product)
            product_mode=1
            ;;
        --tag)
            if (( $# == 0 ))
            then
                echo "Missing value for --tag." >&2
                exit 1
            fi

            tag="$1"
            shift
            ;;
        --target-platform)
            if (( $# == 0 ))
            then
                echo "Missing value for --target-platform." >&2
                exit 1
            fi

            target_platform="$1"
            shift
            ;;
        --targets)
            if (( $# == 0 ))
            then
                echo "Missing value for --targets." >&2
                exit 1
            fi

            while (( $# != 0 )) && [[ "$1" != --* ]]
            do
                targets+=("$1")
                shift
            done
            ;;
        *)
            echo "Unknown argument '$arg'." >&2
            exit 1
            ;;
    esac
done

missing_dependencies=0

check_host_dependency ccache || missing_dependencies=1
check_host_dependency cmake || missing_dependencies=1
check_host_dependency file || missing_dependencies=1
check_host_dependency git || missing_dependencies=1
check_host_dependency make || missing_dependencies=1
check_host_dependency ninja || missing_dependencies=1
check_host_dependency patch || missing_dependencies=1
check_host_dependency python3 || missing_dependencies=1
check_host_dependency which || missing_dependencies=1

if [[ "$target_platform" = "android" ]]
then
    check_host_dependency gradle || missing_dependencies=1
fi

if ((missing_dependencies != 0))
then
    exit 1
fi

if [[ -z "${tag:-}" ]]
then
    tag="${build_type}"
fi

if [[ -f "$script_dir/.setup.conf" ]]
then
    . "$script_dir/.setup.conf"
fi

: "${shell_utils_commit=bfaa4403e50ae92829c6054a2e9146fee6d8c57f}"
: "${shell_utils_repository:=https://github.com/j-jorge/shell-utils}"
: "${paco_commit=9163bb1d378a3828365a425b84d573233cd0e447}"
: "${paco_repository:=https://github.com/j-jorge/cpp-package-manager}"

set_up_host_prefix()
{
    # Shell Utils
    echo -e "\033[1;32mInstalling the shell utils scripts\033[0;0m"
    mkdir --parents "$host_prefix"

    bim-git-clone-repository "$shell_utils_repository" \
                             "$shell_utils_commit" \
                             "$backroom"/repositories/shell-utils

    cd "$backroom"/repositories/shell-utils
    mkdir --parents build
    cd build
    cmake ../build-scripts/cmake -DCMAKE_INSTALL_PREFIX="$host_prefix" \
          > ../../shell-utils.configure.out.txt
    cmake --build . --parallel --target install \
          > ../../shell-utils.build.out.txt

    . "$host_prefix"/share/iscoolentertainment/shell/colors.sh

    export PATH="$host_prefix"/bin:"$PATH"

    # Package manager
    echo -e "${green_bold:-}Installing the package manager.${term_color:-}"
    bim-git-clone-repository "$paco_repository" \
                             "$paco_commit" \
                             "$backroom"/repositories/cpp-package-manager

    cd "$backroom"/repositories/cpp-package-manager
    mkdir --parents build
    cd build
    cmake ../build-scripts/cmake -DCMAKE_INSTALL_PREFIX="$host_prefix" \
          > ../../cpp-package-manager.configure.out.txt
    cmake --build . --parallel --target install \
          > ../../cpp-package-manager.build.out.txt

    # Python
    local python
    python="$(command -v python3)"
    echo -e "${green_bold:-}Installing Python virtual environment ($python).${term_color:-}"
    "$python" -m venv "$python_virtual_environment_path"

    . "$python_virtual_environment_path"/bin/activate
}

unset_android_environment_variables()
{
    # We use the SDK from our internal dependency scripts.
    unset ANDROID_HOME
    unset ANDROID_NDK
    unset ANDROID_NDK_HOME
    unset ANDROID_SDK
    unset ANDROID_SDK_ROOT
}

install_dependencies()
(
    export backroom
    export bim_build_type="$1"
    export bim_package_install_prefix="$2"
    export bim_package_install_platform="$3"
    export bim_packages_root="$backroom"/packages
    export bim_target_platform="$target_platform"
    export bim_product_mode="$product_mode"

    local bim_build_environment
    bim_build_environment="$("$script_dir"/setup/bin/bim-build-environment)"
    export bim_build_environment

    paco-init --prefix "$bim_package_install_prefix" \
              --environment-id "$bim_build_environment"

    grep --invert-match "^#" "$4" \
        | while read -r script
    do
        if [[ -z "${script:-}" ]]
        then
            continue
        fi

        script="$script_dir"/setup/dependencies/recipes/"$script"

        if [[ -f "$script" ]] && [[ -x "$script" ]]
        then
            local start
            start="$(date +%s)"

            "$script"

            local end
            end="$(date +%s)"

            local minutes=$(((end - start) / 60))
            local seconds=$((end - start - 60 * minutes))

            if ((minutes > 0))
            then
                echo "Took $minutes m. $seconds s."
            elif ((seconds >= 10))
            then
                echo "Took $seconds s."
            fi
        else
            echo "Missing dependency script: '$script'." >&2
            exit 1
        fi
    done
)

install_all_dependencies()
{
    # Host dependencies: install everything in $host_prefix. Those are
    # tools to be used by the build system (e.g. tooling).
    echo -e "${green_bold}Installing host dependencies.${term_color}"
    install_dependencies release \
                         "$host_prefix" \
                         linux \
                         "$script_dir"/setup/dependencies/host-dependencies.txt

    # App dependencies: install everything in $bim_app_prefix. Those
    # are dependencies required by the app (e.g. libraries).
    echo -e "${green_bold}Installing app dependencies.${term_color}"
    install_dependencies "$build_type" \
                         "$bim_app_prefix" \
                         "$target_platform" \
                         "$script_dir"/setup/dependencies/app-dependencies.txt
}

configure()
{
    echo -e "${green_bold}Configuring '$build_type'.${term_color}"

    if [[ -f "$build_dir"/build.ninja ]]
    then
        return
    fi

    rm --force --recursive "$build_dir"
    mkdir --parents "$build_dir"

    cmake_options=()
    case "$build_type" in
        asan)
            cmake_options=(-DCMAKE_BUILD_TYPE=RelWithDebInfo
                           -DBIM_ADDRESS_SANITIZER=ON)
            ;;
        debug)
            cmake_options=(-DCMAKE_BUILD_TYPE=Debug)
            ;;
        release)
            cmake_options=(-DCMAKE_BUILD_TYPE=Release
                           -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON
                           -DBIM_PROD_BUILD=ON)
            ;;
        tsan)
            cmake_options=(-DCMAKE_BUILD_TYPE=RelWithDebInfo
                           -DBIM_THREAD_SANITIZER=ON)
            ;;
    esac

    if (( incremental_build == 0 ))
    then
        cmake_options+=(
          -DCMAKE_UNITY_BUILD=ON
          -DCMAKE_UNITY_BUILD_BATCH_SIZE=65535
        )
    fi

    if (( foss_only == 1 ))
    then
        cmake_options+=(-DBIM_PURE_FOSS=ON)
    fi

    cd "$build_dir"
    cmake "$script_dir" -G Ninja \
          -DCMAKE_PREFIX_PATH="$bim_host_prefix" \
          -DCMAKE_FIND_ROOT_PATH="$bim_app_prefix;$bim_host_prefix" \
          -DCMAKE_C_COMPILER_LAUNCHER=ccache \
          -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
          -DBIM_TARGET="$target_platform" \
          -DBIM_TARGET_PREFIX="$bim_app_prefix" \
          "${cmake_options[@]}"
    cd - > /dev/null
}

launch_build()
{
    local targets_arg=()
    local targets_log=""

    if (( ${#targets[@]} != 0 ))
    then
        targets_arg=("--target" "${targets[@]}")
        targets_log=" ($(printf '%s ' "${targets[@]}"))"
        targets_log="${targets_log/ )/)}"
    fi

    echo -e "${green_bold}Building '$build_type'${targets_log}.${term_color}"
    cmake --build "$build_dir" --parallel "${targets_arg[@]}"
}

launch_tests()
{
    local result=0

    "$script_dir"/ci/run-test-programs.sh "$build_dir" \
        || result=$((result + 1))

    "$script_dir"/ci/no-metadata-in-png.sh "$build_dir" \
        || result=$((result + 1))

    if [[ "$target_platform" == linux
              && ( "$build_type" == release || "$build_type" == debug ) ]]
    then
        "$script_dir"/ci/run-server-crash-test.sh "$build_dir" \
            || result=$((result + 1))
    fi

    if [[ "$target_platform" == android \
              && "$build_type" == release ]]
    then
        "$script_dir"/ci/no-path-in-apk.sh "$build_dir" \
            || result=$((result + 1))
    fi

    return "$result"
}

if [[ "$build_type" == release ]]
then
    export CFLAGS="${CFLAGS:-} -O3"
    export CXXFLAGS="${CXXFLAGS:-} -O3"
elif [[ "$build_type" == debug ]] && (( optimized_debug == 1 ))
then
    export CFLAGS="${CFLAGS:-} -Og"
    export CXXFLAGS="${CXXFLAGS:-} -Og"
fi

set_up_host_prefix

if [[ "$target_platform" = "android" ]]
then
    unset_android_environment_variables
fi

export bim_app_prefix="$backroom"/"$target_platform"-"$build_type"
mkdir --parents "$bim_app_prefix"

! build_step_is_enabled dependencies || install_all_dependencies

build_dir="$script_dir"/build/"$target_platform"/"$tag"

if (( incremental_build != 0 ))
then
    build_dir="$build_dir"-incremental
fi

! build_step_is_enabled configure || configure
! build_step_is_enabled build || launch_build

! build_step_is_enabled test || launch_tests
