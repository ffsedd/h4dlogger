#!/bin/sh
# Run monthly on OpenWrt. An interrupted run leaves its work directory for review.
set -eu
export LC_ALL=C
umask 077
cd "${1:-/mnt/data/logs}"
current=$(date +%Y%m)
work=./.archive-work
mkdir "$work" || { echo "Check $work for an active or interrupted archive" >&2; exit 1; }

archive_month() {
    prefix=$1
    archive=$prefix.csv.gz
    shift
    [ ! -L "$archive" ] || exit 1

    # Late messages can create daily logs for an already archived month.
    if [ -f "$archive" ]; then
        gunzip -c < "$archive" > "$work/month"
    else
        : > "$work/month"
    fi

    for source do
        [ -f "$source" ] && [ ! -L "$source" ] || exit 1
        snapshot=$work/${source##*/}
        cp "$source" "$snapshot"
        cat "$snapshot" >> "$work/month"
        # Separate the next record even if power failed mid-line.
        if [ -n "$(tail -c 1 "$snapshot")" ]; then
            printf '\n' >> "$work/month"
        fi
    done

    gzip -c < "$work/month" > "$work/month.gz"
    gunzip -c < "$work/month.gz" > "$work/check"
    cmp "$work/month" "$work/check"
    mv "$work/month.gz" "$archive"
    sync

    for source do
        snapshot=$work/${source##*/}
        # Detach the file before the last comparison. A new append to its
        # original name now creates a separate daily log for the next run.
        cmp "$source" "$snapshot"
        mv "$source" "$work/original"
        cmp "$work/original" "$snapshot"
        rm "$work/original" "$snapshot"
    done
    rm "$work/month" "$work/check"
    echo "Verified $archive ($# daily files)"
}

for file in ./*_[0-9][0-9][0-9][0-9]-[01][0-9]-[0-3][0-9].log; do
    [ -f "$file" ] || continue
    prefix=${file%-??.log}
    device=${prefix%_*}
    case "${device#./}" in ''|*[!A-Za-z0-9_-]*) continue ;; esac
    month=${prefix##*_}
    case "$month" in ????-0[1-9]|????-1[012]) ;; *) continue ;; esac
    [ "${month%-*}${month#*-}" -lt "$current" ] || continue
    archive_month "$prefix" "$prefix"-[0-3][0-9].log
done
rmdir "$work"
