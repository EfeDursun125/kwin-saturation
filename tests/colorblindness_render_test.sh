#!/usr/bin/env bash
set -euo pipefail

plugin=$1
probe=$2
cli=$3

if [[ ${4:-} != private ]]; then
	for program in kwin_wayland spectacle kwriteconfig6; do
		if ! command -v "$program" >/dev/null; then
			echo "Skipping compositor test: $program is unavailable."
			exit 77
		fi
	done
	TEST_QDBUS=''
	for candidate in qdbus6 qdbus-qt6 /usr/lib/qt6/bin/qdbus /usr/lib64/qt6/bin/qdbus; do
		if command -v "$candidate" >/dev/null; then
			export TEST_QDBUS="$candidate"
			break
		fi
	done
	if [[ -z ${TEST_QDBUS:-} ]]; then
		echo "Skipping compositor test: Qt 6 qdbus is unavailable."
		exit 77
	fi

	runtime=$(mktemp -d)
	cleanup() {
		# The private document portal may still be unmounting its runtime directory.
		for i in {1..20}; do
			if rm -rf -- "$runtime" 2>/dev/null; then
				return
			fi
			sleep 0.1
		done
		rm -rf -- "$runtime"
	}
	trap cleanup EXIT
	export XDG_RUNTIME_DIR="$runtime"
	export XDG_CONFIG_HOME="$runtime/config" XDG_CONFIG_DIRS="$runtime/system"
	export XDG_CACHE_HOME="$runtime/cache" XDG_DATA_HOME="$runtime/data" XDG_STATE_HOME="$runtime/state"
	export XDG_SESSION_TYPE=wayland WAYLAND_DISPLAY=vibrance-test QT_QPA_PLATFORM=wayland
	export LIBGL_ALWAYS_SOFTWARE=1 QT_PLUGIN_PATH="$runtime/plugins"
	unset DISPLAY WAYLAND_SOCKET DBUS_SESSION_BUS_ADDRESS
	mkdir -p "$XDG_CONFIG_HOME" "$XDG_CONFIG_DIRS" "$QT_PLUGIN_PATH/kwin/effects/plugins"
	ln -s "$plugin" "$QT_PLUGIN_PATH/kwin/effects/plugins/saturationeffect.so"
	dbus-run-session -- bash "$0" "$@" private
	exit
fi

cd "$XDG_RUNTIME_DIR"
cat > "$XDG_CONFIG_HOME/kwinrulesrc" <<'RULES'
[General]
count=1
rules=vibrance
[vibrance]
Description=Position test swatch across virtual displays
wmclass=vibranceprobe
wmclassmatch=1
position=40,40
positionrule=2
size=880,220
sizerule=2
RULES

kwin_wayland --virtual --socket "$WAYLAND_DISPLAY" --width 480 --height 360 --output-count 2 \
	--no-global-shortcuts --no-lockscreen --no-kactivities >kwin.log 2>&1 &
kwin_pid=$!
trap 'kill "$kwin_pid" 2>/dev/null || true; wait "$kwin_pid" 2>/dev/null || true' EXIT
effects=("$TEST_QDBUS" org.kde.KWin /Effects)
for i in {1..75}; do
	if [[ $( "${effects[@]}" org.kde.kwin.Effects.isEffectSupported saturationeffect 2>/dev/null || true ) == true ]]; then
		break
	fi
	if ! kill -0 "$kwin_pid" 2>/dev/null; then
		cat kwin.log
		exit 1
	fi
	sleep 0.2
done
[[ $( "${effects[@]}" org.kde.kwin.Effects.isEffectSupported saturationeffect ) == true ]]

"$probe" >screens 2>window.log &
window_pid=$!
trap 'kill "$window_pid" "$kwin_pid" 2>/dev/null || true; wait "$window_pid" "$kwin_pid" 2>/dev/null || true' EXIT
for i in {1..50}; do
	mapfile -t names < <(sort -nk2 screens | cut -d' ' -f1)
	[[ ${#names[@]} == 2 ]] && break
	sleep 0.2
done
[[ ${#names[@]} == 2 ]]

capture() {
	sleep 0.6
	timeout 15s spectacle -b -n -f -o "$XDG_RUNTIME_DIR/$1.png"
}

bash "$cli" 1.0
bash "$cli" --output "${names[0]}" 0.0
capture baseline
[[ $( "${effects[@]}" org.kde.kwin.Effects.loadEffect colorblindnesscorrection ) == true ]]
capture corrected
bash "$cli" --output "${names[0]}" 1.0
bash "$cli" --output "${names[1]}" 0.0
capture swapped
"${effects[@]}" org.kde.kwin.Effects.unloadEffect colorblindnesscorrection
capture restored
"$probe" baseline.png corrected.png swapped.png restored.png

balance() {
	bash "$cli" --output "${names[0]}" --temperature "$1"
	bash "$cli" --output "${names[1]}" --tint "$2"
	kwriteconfig6 --file kwinrc --group Effect-saturationeffect --key Enabled "$3"
	"${effects[@]}" org.kde.kwin.Effects.reconfigureEffect saturationeffect
}

bash "$cli" --output "${names[0]}" 0.0
bash "$cli" --output "${names[1]}" 1.0
balance 60 60 true
capture whitebalance
capture whitebalance_again
balance -60 -60 true
capture whitebalance_reversed
balance -60 -60 false
capture whitebalance_paused
[[ $(bash "$cli" --output "${names[0]}" --temperature) == -60 ]]
# Resetting a display also clears its temperature and tint.
bash "$cli" --output "${names[0]}" default
bash "$cli" --output "${names[1]}" default
[[ $(bash "$cli" --output "${names[0]}" --temperature) == 0 ]]
[[ $(bash "$cli" --output "${names[1]}" --tint) == 0 ]]
capture whitebalance_neutral
"$probe" --white-balance whitebalance.png whitebalance_again.png whitebalance_reversed.png whitebalance_paused.png whitebalance_neutral.png
