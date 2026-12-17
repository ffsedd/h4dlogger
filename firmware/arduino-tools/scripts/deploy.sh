#!/usr/bin/env bash
set -euo pipefail
runner=$1
shift
PS3="Device: "
select device in "$@" Cancel; do
    [[ $device != Cancel ]] || exit 0
    if [[ -n $device ]]; then break; fi
done
[[ -n ${device:-} ]] || exit 0
PS3="Operation: "
select action in ota flash upload compile Cancel; do
    [[ $action != Cancel ]] || exit 0
    if [[ -n $action ]]; then break; fi
done
[[ -n ${action:-} ]] || exit 0
echo "$action on $device ($BOARD)"
if [[ $action == upload || $action == flash ]]; then echo "Port $PORT"; fi
read -r -p "Proceed? [y/N] " answer || exit 0
[[ $answer == [yY] ]] || exit 0
exec "$runner" --no-print-directory "$action" "ID=${device%% *}"
