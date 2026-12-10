#!/usr/bin/env bash
# AIR layout guard: hot browser/SD/save routines and the banks they touch.
set -euo pipefail

repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
elf=${1:-${AIR_ELF:-"$repo_root/build-verify/ezairverify.elf"}}
devkitarm=${DEVKITARM:-${DEVKITPRO:-/opt/devkitpro}/devkitARM}
nm="$devkitarm/bin/arm-none-eabi-nm"

if [[ ! -x "$nm" || ! -f "$elf" ]]; then
	printf 'Missing devkitARM nm or linked ELF: %s\n' "$elf" >&2
	exit 1
fi

symbol_record()
{
	"$nm" -S --radix=x "$elf" | awk -v name="$1" '$4 == name && !found { print $1, $2; found = 1 }'
}

check_range()
{
	local label=$1
	local record=$2
	local lower=$3
	local upper=$4
	local address size start bytes

	if [[ -z "$record" ]]; then
		printf 'Missing linked symbol: %s\n' "$label" >&2
		exit 1
	fi
	read -r address size <<< "$record"
	start=$((16#$address))
	bytes=$((16#$size))
	if (( start < lower || start + bytes > upper )); then
		printf '%s is outside its expected memory range: 0x%s + 0x%s\n' "$label" "$address" "$size" >&2
		exit 1
	fi
}

# These routines switch cartridge pages, stream SD sectors and drive the save
# chip. They must stay in IWRAM so they cannot be interrupted by a bus conflict.
for symbol in SetRompageWithHardReset Read_SD_sectors Write_SD_sectors \
	Refresh_filename Loadsavefile Save_savefile \
	Block_Erase WriteFlash_with64word Save_info_2_NOR
do
	record=$(symbol_record "$symbol")
	check_range "$symbol" "$record" 0x03000000 0x03008000
done

# NorPollStable must never exist as an out-of-line ROM copy: it is
# called after SetRompage_MODE remaps the ROM aperture to the NOR
# data page, where a ROM-resident loop would execute from the wrong
# page on hardware (the 2026-12-10 audit bug). Absent (inlined into
# the IWRAM callers) or IWRAM-resident both pass; ROM fails.
record=$(symbol_record "NorPollStable")
if [ -n "$record" ]; then
	check_range "NorPollStable" "$record" 0x03000000 0x03008000
fi

# Pointer-heavy indexes and the read staging buffer live in EWRAM.
for symbol in pFilename_buffer pFolder pReadCache SAV_info_buffer NOR_FAT_buffer
do
	record=$(symbol_record "$symbol")
	check_range "$symbol" "$record" 0x02000000 0x02040000
done

data_end=$("$nm" -n "$elf" | awk '$3 == "__data_end__" && !found { print $1; found = 1 }')
irq_sp=$("$nm" -n "$elf" | awk '$3 == "__sp_irq" && !found { print $1; found = 1 }')
if [[ -z "$data_end" || -z "$irq_sp" ]]; then
	printf 'Missing IWRAM data-end or IRQ-stack symbols.\n' >&2
	exit 1
fi
gap=$((16#$irq_sp - 16#$data_end))
if (( gap < 512 )); then
	printf 'IWRAM static-to-IRQ-stack gap is too small: %u bytes\n' "$gap" >&2
	exit 1
fi

heap_start=$("$nm" -n "$elf" | awk '$3 == "__eheap_start" && !found { print $1; found = 1 }')
heap_end=$("$nm" -n "$elf" | awk '$3 == "__eheap_end" && !found { print $1; found = 1 }')
if [[ -z "$heap_start" || -z "$heap_end" ]]; then
	printf 'Missing EWRAM heap symbols.\n' >&2
	exit 1
fi
ewram_free=$((16#$heap_end - 16#$heap_start))
if (( ewram_free < 4096 )); then
	printf 'EWRAM free space is below the 4 KiB build reserve: %u bytes\n' "$ewram_free" >&2
	exit 1
fi

printf 'AIR layout: IWRAM hot routines and EWRAM indexes in range; IWRAM stack gap %u bytes; EWRAM free %u bytes (static layout guard, not runtime high-water).\n' \
	"$gap" "$ewram_free"
