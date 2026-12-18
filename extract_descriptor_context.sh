#!/usr/bin/env bash
set -euo pipefail

usage() {
  printf 'Usage: %s [path/to/main.c]\n' "${0##*/}" >&2
  exit 2
}

if (($# > 1)); then
  usage
fi

script_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
source_file=${1:-"$script_dir/src/main.c"}

if [[ ! -r $source_file ]]; then
  printf 'Cannot read source file: %s\n' "$source_file" >&2
  exit 1
fi

printf 'Source: %s\n' "$source_file"
printf '\n=== libusb / descriptor field names ===\n'
if ! grep -n -C 12 -E 'libusb_get_config_descriptor|bDescriptorType|wTotalLength' \
  "$source_file"; then
  printf 'No libusb_get_config_descriptor, bDescriptorType, or wTotalLength identifiers found.\n'
  printf 'This firmware builds and serves USB descriptors directly; see the device-side sections below.\n'
fi

printf '\n=== Device-side descriptor definitions and handling ===\n'
if ! grep -n -C 12 -E \
  'device_descriptor|template_descriptor|configuration_descriptor|build_configuration_descriptor|get_descriptor|configure_descriptor_reply' \
  "$source_file"; then
  printf 'No matching device-side descriptor code found.\n' >&2
  exit 1
fi
