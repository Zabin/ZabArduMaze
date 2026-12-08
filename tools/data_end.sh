#!/usr/bin/env bash
# Prints the first free RAM address after .data and .bss of an AVR ELF
# (RAM starts at 0x100 on the ATmega32u4). The stack grows down toward it.
set -euo pipefail
size=$(avr-size -A "$1" | awk '$1==".data" || $1==".bss" {s += $2} END {print s}')
printf '0x%x\n' $((0x100 + size))
