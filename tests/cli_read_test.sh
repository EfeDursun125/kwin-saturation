#!/usr/bin/env bash
set -euo pipefail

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

kwriteconfig6 "${group[@]}" --key Saturation --delete
kwriteconfig6 --file kdeglobals --group Effect-saturationeffect --key Saturation 1.6
expect_level 1.6
