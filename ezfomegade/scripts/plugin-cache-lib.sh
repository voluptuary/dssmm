# Shared cache scaffolding for the plugin build-*.sh scripts.
# Caller sets PLUGIN_NAME (artifact base name, e.g. s8gba, mp3, agv),
# PLUGIN_TAG (upper-case env prefix, e.g. S8GBA), PLUGIN_REVISIONS
# (key material lines), optionally PLUGIN_CACHE_SUBDIR (default
# PLUGIN_NAME) and PLUGIN_KEY_EXTRA. Then:
#   plugin_cache_setup <vendor-dir...>
#   plugin_cache_try_hit <output>   (exits 0 on cache hit)
#   plugin_cache_store <elf-src> <gba-src>
#   plugin_env_setup
# The cache key covers this helper, the caller script ($0), the
# revisions, PLUGIN_KEY_EXTRA and every vendor dir passed to setup,
# so a source change always produces a fresh build.

plugin_cache_setup() {
    local tag=$1
    shift
    local d
    vendor_hash=$(for d in "$@"; do
        (cd -- "$d" && find . -type f -print0 | sort -z | xargs -0 sha256sum)
    done | sha256sum | cut -d' ' -f1)
    local cache_var="DSSMM_${tag}_CACHE" no_cache_var="DSSMM_${tag}_NO_CACHE"
    cache_root=${!cache_var:-${XDG_CACHE_HOME:-${HOME:-/tmp}/.cache}/dssmm/${PLUGIN_CACHE_SUBDIR:-$PLUGIN_NAME}}
    cache_key=$( { cat -- "$0" "${BASH_SOURCE[0]}"; printf '%s\n%s\n%s\n' \
        "$PLUGIN_REVISIONS" "${PLUGIN_KEY_EXTRA:-}" "$vendor_hash"; } | sha256sum | cut -d' ' -f1 )
    cache_dir=$cache_root/$cache_key
    use_cache=1
    [ -n "${!no_cache_var:-}" ] && use_cache=0
    if [ "$use_cache" = 1 ]; then
        mkdir -p -- "$cache_root"
        if command -v flock >/dev/null 2>&1; then
            exec 9>"$cache_root/$cache_key.lock"
            flock 9
        fi
    fi
}

plugin_cache_try_hit() {
    local output=$1
    if [ "$use_cache" = 1 ]; then
        if [ -f "$cache_dir/$PLUGIN_NAME.gba" ] && [ -f "$cache_dir/$PLUGIN_NAME.elf" ]; then
            cp -- "$cache_dir/$PLUGIN_NAME.elf" "${output%.gba}.elf"
            cp -- "$cache_dir/$PLUGIN_NAME.gba" "$output"
            exit 0
        fi
    fi
}

plugin_cache_store() {
    local elf_src=$1 gba_src=$2
    if [ "$use_cache" = 1 ]; then
        mkdir -p -- "$cache_dir"
        cp -- "$elf_src" "$cache_dir/$PLUGIN_NAME.elf.tmp"
        cp -- "$gba_src" "$cache_dir/$PLUGIN_NAME.gba.tmp"
        mv -- "$cache_dir/$PLUGIN_NAME.elf.tmp" "$cache_dir/$PLUGIN_NAME.elf"
        mv -- "$cache_dir/$PLUGIN_NAME.gba.tmp" "$cache_dir/$PLUGIN_NAME.gba"
    fi
}

plugin_env_setup() {
    export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
    export DEVKITARM="${DEVKITARM:-$DEVKITPRO/devkitARM}"
    export LIBGBA="${LIBGBA:-$DEVKITPRO/libgba}"
    export PATH="$DEVKITARM/bin:$PATH"
}
