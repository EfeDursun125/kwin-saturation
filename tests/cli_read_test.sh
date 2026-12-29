#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C.UTF-8

cli=$1
test_config_dir=$(mktemp -d)
trap 'rm -rf -- "$test_config_dir"' EXIT
export XDG_CONFIG_HOME="$test_config_dir"
export XDG_CONFIG_DIRS="$test_config_dir/system"

group=(--file kwinrc --group Effect-saturationeffect)
output=("${group[@]}" --group Outputs --key DP-1)

expect_level() {
	local expected=$1 actual
	actual=$(bash "$cli" --output DP-1)
	if [[ "$actual" != "$expected" ]]; then
		echo "Expected $expected, got $actual" >&2
		exit 1
	fi
}

expect_level 1.25
kwriteconfig6 "${group[@]}" --key Saturation 1.4
expect_level 1.4

for invalid in '' nan inf banana '1,5' '1e309' '1e-999'; do
	kwriteconfig6 "${output[@]}" -- "$invalid"
	expect_level 1.4
done

kwriteconfig6 "${output[@]}" -- -1
expect_level 0
kwriteconfig6 "${output[@]}" 99
expect_level 2.5
kwriteconfig6 "${output[@]}" 2.5
expect_level 2.5
kwriteconfig6 "${output[@]}" 0
expect_level 0
kwriteconfig6 "${output[@]}" 1.50
expect_level 1.50
kwriteconfig6 "${output[@]}" -- $'\u00a0+1.5e0\t'
expect_level +1.5e0
kwriteconfig6 "${output[@]}" --delete

kwriteconfig6 "${group[@]}" --key Saturation nan
expect_level 1.25
kwriteconfig6 "${group[@]}" --key Saturation 99
expect_level 2.5
kwriteconfig6 "${group[@]}" --key Saturation -- -1
expect_level 0

# The shared-default query retains its status and usage output.
if actual=$(bash "$cli" 2>"$test_config_dir/usage"); then
	exit 1
fi
[[ "$actual" == 'current saturation: 0' ]]
[[ -s "$test_config_dir/usage" ]]

expect_adjustment() {
	local expected=$1 actual
	actual=$(bash "$cli" --output DP-1 --tint)
	if [[ "$actual" != "$expected" ]]; then
		echo "Expected tint $expected, got $actual" >&2
		exit 1
	fi
}

tint=("${group[@]}" --group Tint --key DP-1)
expect_adjustment 0
for pair in 25=25 -25=-25 +7=7 ' 08 =8' 999=100 -999=-100 1.5=0 banana=0 =0 2147483648=0 99999999999999999999=0; do
	kwriteconfig6 "${tint[@]}" -- "${pair%=*}"
	expect_adjustment "${pair##*=}"
done
kwriteconfig6 "${tint[@]}" 12
[[ $(bash "$cli" --output DP-1 --temperature) == 0 ]]

# Rejected values must leave the saved setting alone.
for invalid in 101 -101 1.5 banana ''; do
	if bash "$cli" --output DP-1 --tint "$invalid" 2>/dev/null; then
		echo "Accepted invalid tint: $invalid" >&2
		exit 1
	fi
done
if bash "$cli" --tint 5 2>/dev/null; then
	echo "Accepted a tint without a display" >&2
	exit 1
fi
expect_adjustment 12
