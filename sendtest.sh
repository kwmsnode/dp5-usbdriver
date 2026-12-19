#!/usr/bin/env bash
set -u

usage() {
  printf 'Usage: %s [/dev/ttyACM0]\n' "${0##*/}" >&2
  exit 2
}

if (($# > 1)); then
  usage
fi

if (($# == 1)); then
  device=$1
else
  shopt -s nullglob
  ports=(/dev/ttyACM* /dev/ttyUSB*)
  shopt -u nullglob

  if ((${#ports[@]} == 0)); then
    printf 'No serial device found. Specify one, for example: %s /dev/ttyACM0\n' "${0##*/}" >&2
    exit 1
  fi
  if ((${#ports[@]} != 1)); then
    printf 'Several serial devices found; specify one explicitly:\n' >&2
    printf '  %s\n' "${ports[@]}" >&2
    exit 1
  fi
  device=${ports[0]}
fi

if [[ ! -c $device ]]; then
  printf 'Not a character device: %s\n' "$device" >&2
  exit 1
fi

if ! stty -F "$device" 115200 raw -echo -ixon -ixoff -crtscts cs8 -cstopb -parenb; then
  printf 'Could not configure %s. Check permissions and that it is not in use.\n' "$device" >&2
  exit 1
fi

if ! exec 3<> "$device"; then
  printf 'Could not open %s. Check permissions (often the dialout group) and that it is not in use.\n' "$device" >&2
  exit 1
fi
trap 'exec 3>&-' EXIT

printf 'Connected to %s. Enter ASCII letters/digits (up to 63 characters); type quit to exit.\n' "$device"

while true; do
  IFS= read -r -p '> ' input || break

  if [[ $input == quit ]]; then
    break
  fi
  if [[ ! $input =~ ^[A-Za-z0-9]{1,63}$ ]]; then
    printf 'Please enter 1-63 ASCII letters or digits.\n'
    continue
  fi

  if ! printf '%s\n' "$input" >&3; then
    printf 'Write to %s failed.\n' "$device" >&2
    exit 1
  fi

  response=
  if IFS= read -r -t 5 response <&3; then
    printf 'Echo: %s\n' "$response"
    if [[ $response != "$input" ]]; then
      printf 'Warning: received text does not match the input.\n' >&2
    fi
  else
    if [[ -n $response ]]; then
      printf 'Partial echo (no newline before timeout): %q\n' "$response"
      if [[ $response != "$input" ]]; then
        printf 'Warning: partial response does not match the input.\n' >&2
      fi
    fi
    printf 'Timed out waiting for echo from %s.\n' "$device" >&2
  fi
done
