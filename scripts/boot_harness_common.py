"""Shared boot-pipeline harness helpers for DSSMM lanes.

Stage 1 (host): a bootloader model walks a real FAT12/16/32 or exFAT SD
image, finds the lane kernel file by long/short name and follows its
cluster chain (fragmentation included), yielding exactly the bytes the
cartridge boot loader would map into ROM space.

Stage 2 (mGBA): each lane rebuilds its payload with only cart-boundary
symbols wrapped (see that lane's tests/boot-bridge.c) and embeds the SD
image at CARD_OFFSET with the 24-byte SAIR metadata header consumed by
the bridge. FatFs, settings parsing, menu drawing and any firmware
update prompt are the stock implementations. The stock bootloader's own
FAT reader and FPGA/supercard SPI paths remain modeled, not silicon.

Hardware gaps and harness coverage (analyzed 2026-12-08):

============================  ===================================  ==========================
Boundary                      Modeled here                         Not modeled (residual risk)
============================  ===================================  ==========================
SD transport                  Sector image incl. fragmentation;  Real card latency, busy
                                fault injection via fault word     states, init, CRC errors
FPGA/cart registers           Write-sinks; page state tracked    Actual ROM remapping on
                                where a lane bridge models it      page switches (mGBA ROM
                                (ezfair SRAM banking wraps)        is fixed)
NOR flash                     Shadow catalog/sav-info storage    Erase/program timing,
                                (ezfair), corrupt-on-save fault    toggle polling, wear
Save SRAM banking             ezfair: SetRampage/WriteSram/        FPGA unlock-sequence
                                ReadSram wrapped with bank         timing subtleties
                                offset over the SRAM window
RTC                           Modes: valid, garbage, zero,       Real chip NACK patterns
                                alternating-timeout (4), drift (5) beyond alternating pattern
Keys                          Scripts incl. bounce (4) and       Contact bounce duration,
                                R-held-at-boot (5) where the       held-at-boot combinations
                                lane bridge implements them        beyond scripted forms
Memory limits                 Canary fills of free EWRAM heap    Hardware-only IRQ/DMA
                                and IWRAM stack gap; magenta       timing races (ROM
                                palette violation marker           waitstates, LCD timing)
Power-on state                Canaries double as garbage fill;   BIOS logo path, RAM
                                optional VRAM garbage (flag 4)     retention/power glitches
FPGA firmware update (SPI)    Prompt logic runs; optional busy   Real SPI bitstream write
                                polling model (flag 1)             to FPGA, brick risk
============================  ===================================  ==========================

Fault word (SAIR metadata u32[5], see pack_fault_word):
  bits 0-3   SD fault mode: 0 none, 1 periodic (every param-th call
             fails), 2 startup (first param calls fail),
             3 bad window (reads touching sectors
             [param, param+63] fail)
  bits 4-15  SD fault parameter (period / count / window start)
  bits 16+   flags: 1 = SPI busy model, 2 = NOR corrupt-on-save,
             4 = VRAM garbage fill at first SD init,
             8 = seed synthetic NOR catalog when shadow is empty/erased
             (ezfair bridge)
"""
import hashlib
import struct
import subprocess
from pathlib import Path

from PIL import ImageGrab

CARD_OFFSET = 0x400000
ROM_LIMIT = 0x2000000
SECTOR = 512
DEFAULT_TARGET = "ezairkernel.bin"




def u16(data, off):
    return struct.unpack_from("<H", data, off)[0]


def u32(data, off):
    return struct.unpack_from("<I", data, off)[0]


def u64(data, off):
    return struct.unpack_from("<Q", data, off)[0]


# ---------------------------------------------------------------------------
# Host-side bootloader model: FAT12/16/32 and exFAT chain following.

def fat_entry(img, fat_start, fat_bits, cluster):
    if fat_bits == 32:
        return u32(img, fat_start + cluster * 4) & 0x0FFFFFFF
    if fat_bits == 16:
        return u16(img, fat_start + cluster * 2)
    offset = fat_start + cluster * 3 // 2  # FAT12
    value = u16(img, offset)
    return value >> 4 if cluster & 1 else value & 0x0FFF


def fat_eoc(fat_bits, value):
    return value >= {12: 0x0FF8, 16: 0xFFF8, 32: 0x0FFFFFF8}[fat_bits]


def lfn_chars(entry):
    raw = entry[1:11] + entry[14:26] + entry[28:32]
    text = raw.decode("utf-16le", errors="replace")
    return text.split("\x00", 1)[0].rstrip("\uffff")


def parse_fat_dir(img, chunks):
    """Yield (candidate names, first cluster, size) for each file entry."""
    lfn_parts = {}
    for entry in chunks:
        if len(entry) < 32:
            break
        if entry[0] == 0x00:
            break
        if entry[0] == 0xE5:
            lfn_parts = {}
            continue
        attr = entry[11]
        if attr == 0x0F:  # LFN fragment
            lfn_parts[entry[0] & 0x1F] = lfn_chars(entry)
            continue
        if attr & 0x08:  # volume label
            lfn_parts = {}
            continue
        stem = entry[0:8].decode("ascii", errors="replace").rstrip()
        ext = entry[8:11].decode("ascii", errors="replace").rstrip()
        short = stem + ("." + ext if ext else "")
        names = [short]
        if lfn_parts:
            names.insert(0, "".join(lfn_parts[k] for k in sorted(lfn_parts)))
        lfn_parts = {}
        first = (u16(entry, 20) << 16) | u16(entry, 26)
        yield names, first, u32(entry, 28), bool(attr & 0x10)


def extract_fat(img, target):
    bps = u16(img, 11)
    spc = img[13]
    reserved = u16(img, 14)
    nfats = img[16]
    root_entries = u16(img, 17)
    fat_size = u16(img, 22) or u32(img, 36)
    total = u16(img, 19) or u32(img, 32)
    root_sectors = (root_entries * 32 + bps - 1) // bps
    data_sectors = total - (reserved + nfats * fat_size + root_sectors)
    clusters = data_sectors // spc if spc else 0
    fat_bits = 32 if clusters >= 65525 else (16 if clusters >= 4085 else 12)
    fat_start = reserved * bps
    root_start = (reserved + nfats * fat_size) * bps
    data_start = root_start + root_sectors * bps
    cluster_bytes = spc * bps

    def cluster_bytes_at(cluster):
        off = data_start + (cluster - 2) * cluster_bytes
        return img[off:off + cluster_bytes]

    # Directory chunks in on-disk order.
    chunks = []
    if root_entries:
        root = img[root_start:root_start + root_sectors * bps]
        chunks = [root[i:i + 32] for i in range(0, len(root), 32)]
    else:
        cluster = u32(img, 44)  # FAT32 root cluster
        seen = set()
        while 2 <= cluster and cluster not in seen:
            seen.add(cluster)
            data = cluster_bytes_at(cluster)
            chunks += [data[i:i + 32] for i in range(0, len(data), 32)]
            nxt = fat_entry(img, fat_start, 32, cluster)
            if fat_eoc(32, nxt):
                break
            cluster = nxt

    for names, first, size, is_dir in parse_fat_dir(img, chunks):
        if is_dir or target.lower() not in [n.lower() for n in names]:
            continue
        chain = []
        cluster = first
        seen = set()
        while 2 <= cluster and cluster not in seen:
            seen.add(cluster)
            chain.append(cluster)
            nxt = fat_entry(img, fat_start, fat_bits, cluster)
            if fat_eoc(fat_bits, nxt) or (len(chain) * cluster_bytes) >= size:
                break
            cluster = nxt
        data = b"".join(cluster_bytes_at(c) for c in chain)[:size]
        return {"fs": f"FAT{fat_bits}", "first_cluster": first,
                "clusters": len(chain), "data": data, "chain": chain}
    return None


def extract_exfat(img, target):
    bps = 1 << img[108]
    spc_sectors = 1 << img[109]
    cluster_bytes = bps * spc_sectors
    fat_start = u32(img, 80) * bps
    heap_start = u32(img, 88) * bps
    root_cluster = u32(img, 96)

    def cluster_offset(cluster):
        return heap_start + (cluster - 2) * cluster_bytes

    def fat_next(cluster):
        return u32(img, fat_start + cluster * 4)

    # Root directory cluster chain.
    entries = []
    cluster = root_cluster
    seen = set()
    while 2 <= cluster and cluster not in seen:
        seen.add(cluster)
        off = cluster_offset(cluster)
        data = img[off:off + cluster_bytes]
        entries += [data[i:i + 32] for i in range(0, len(data), 32)]
        cluster = fat_next(cluster)
        if cluster >= 0xFFFFFFF8:
            break

    current = None

    def finish(record):
        if record and record.get("first") is not None:
            name = "".join(record["parts"])
            if record.get("need"):
                name = name[:record["need"]]
            return name, record
        return None

    records = []
    for entry in entries:
        etype = entry[0]
        if etype == 0x00:
            break
        if not etype & 0x80:
            current = None
            continue
        if etype == 0x85:
            done = finish(current)
            if done:
                records.append(done)
            current = {"parts": [], "need": 0, "first": None,
                       "size": None, "no_fat": False}
        elif etype == 0xC0 and current is not None:
            current["no_fat"] = bool(entry[1] & 0x02)
            current["first"] = u32(entry, 20)
            current["size"] = u64(entry, 24)
        elif etype == 0xC1 and current is not None:
            current["need"] = entry[3]
            current["parts"].append(
                entry[4:34].decode("utf-16le", errors="replace").split("\x00", 1)[0])
    done = finish(current)
    if done:
        records.append(done)

    for name, record in records:
        if name.lower() != target.lower():
            continue
        size = record["size"]
        first = record["first"]
        count = (size + cluster_bytes - 1) // cluster_bytes
        if record["no_fat"]:
            chain = list(range(first, first + count))
        else:
            chain = []
            cluster = first
            local_seen = set()
            while 2 <= cluster and cluster not in local_seen and len(chain) < count:
                local_seen.add(cluster)
                chain.append(cluster)
                cluster = fat_next(cluster)
                if cluster >= 0xFFFFFFF8:
                    break
        data = b"".join(img[cluster_offset(c):cluster_offset(c) + cluster_bytes]
                        for c in chain)[:size]
        return {"fs": "exFAT", "first_cluster": first,
                "clusters": len(chain), "data": data, "chain": chain}
    return None


def bootloader_extract(image_path, target=DEFAULT_TARGET):
    img = image_path.read_bytes()
    if len(img) < SECTOR or img[510:512] != b"\x55\xaa":
        raise ValueError(f"{image_path}: no valid boot-sector signature")
    if img[3:11] == b"EXFAT   ":
        result = extract_exfat(img, target)
    else:
        result = extract_fat(img, target)
    if result is None:
        raise ValueError(f"{image_path}: {target} not found by bootloader model")
    chain = result["chain"]
    runs = 1 + sum(1 for a, b in zip(chain, chain[1:]) if b != a + 1) if chain else 0
    result["runs"] = runs
    result["sha256"] = hashlib.sha256(result["data"]).hexdigest()
    return result


def write_exfat_file(img, name, data):
    """Append one file to an exFAT image's root directory (mtools has no
    exFAT support). Handles allocation bitmap marking, the NoFatChain
    contiguous case, and 15-char name-entry splitting."""
    bps = 1 << img[108]
    cluster_bytes = bps * (1 << img[109])
    fat_start = u32(img, 80) * bps
    heap_start = u32(img, 88) * bps
    cluster_count = u32(img, 92)
    root_cluster = u32(img, 96)

    def coff(cluster):
        return heap_start + (cluster - 2) * cluster_bytes

    need = (len(data) + cluster_bytes - 1) // cluster_bytes
    free = [c for c in range(2, cluster_count + 2)
            if u32(img, fat_start + c * 4) == 0]
    if len(free) < need:
        raise ValueError("exFAT writer: not enough free clusters")
    chain = free[:need]
    contiguous = chain == list(range(chain[0], chain[0] + need))
    for index, cluster in enumerate(chain):
        chunk = data[index * cluster_bytes:(index + 1) * cluster_bytes]
        img[coff(cluster):coff(cluster) + cluster_bytes] = chunk.ljust(cluster_bytes, b"\0")
    if not contiguous:
        for index, cluster in enumerate(chain):
            struct.pack_into("<I", img, fat_start + cluster * 4,
                             chain[index + 1] if index + 1 < len(chain) else 0xFFFFFFFF)

    # Root directory slots in cluster-chain order, with absolute offsets.
    slots = []
    cluster = root_cluster
    seen = set()
    bitmap_cluster = None
    while 2 <= cluster and cluster not in seen:
        seen.add(cluster)
        base = coff(cluster)
        for i in range(0, cluster_bytes, 32):
            entry = bytes(img[base + i:base + i + 32])
            slots.append((base + i, entry))
            if entry[0] == 0x81 and bitmap_cluster is None:
                bitmap_cluster = u32(entry, 20)
        cluster = u32(img, fat_start + cluster * 4)
        if cluster >= 0xFFFFFFF8:
            break
    if bitmap_cluster is not None:
        bitmap_base = coff(bitmap_cluster)
        for cluster in chain:
            bit = cluster - 2
            img[bitmap_base + bit // 8] |= 1 << (7 - bit % 8)

    name_hash = 0
    for char in name.upper():
        name_hash = ((((name_hash & 1) << 15) | (name_hash >> 1)) + ord(char)) & 0xFFFF

    stream = bytearray(32)
    stream[0] = 0xC0
    stream[1] = 0x02 if contiguous else 0x00  # NoFatChain
    stream[3] = len(name)
    struct.pack_into("<H", stream, 4, name_hash)
    struct.pack_into("<Q", stream, 8, len(data))
    struct.pack_into("<I", stream, 20, chain[0])
    struct.pack_into("<Q", stream, 24, len(data))

    name_entries = []
    encoded = name.encode("utf-16le")
    for start in range(0, len(name), 14):  # 14 UTF-16 chars fit in bytes 4..31
        entry = bytearray(32)
        entry[0] = 0xC1
        entry[3] = len(name)
        part = encoded[start * 2:(start + 14) * 2]
        entry[4:4 + len(part)] = part
        name_entries.append(bytes(entry))

    file_entry = bytearray(32)
    file_entry[0] = 0x85
    file_entry[1] = 1 + len(name_entries)
    struct.pack_into("<H", file_entry, 4, 0x20)  # archive
    blob = bytes(file_entry) + bytes(stream) + b"".join(name_entries)
    checksum = 0
    for index, byte in enumerate(blob):
        if index in (2, 3):
            continue
        checksum = ((((checksum & 1) << 15) | (checksum >> 1)) + byte) & 0xFFFF
    struct.pack_into("<H", file_entry, 2, checksum)
    blob = bytes(file_entry) + bytes(stream) + b"".join(name_entries)

    needed = 2 + len(name_entries)  # file entry + stream entry + name entries
    for index, (_offset, entry) in enumerate(slots):
        if entry[0] == 0x00 and index + needed <= len(slots):
            for slot in range(needed):
                target = slots[index + slot][0]
                img[target:target + 32] = blob[slot * 32:(slot + 1) * 32]
            return img
    raise ValueError("exFAT writer: no free root directory slot")


# ---------------------------------------------------------------------------
# SD image creation (optionally with a fragmented kernel file).

def make_sd_image(fs, size_mb, package_path, target, fragment, out_path):
    sizes = {"fat12": max(8, size_mb), "fat16": max(16, size_mb),
             "fat32": max(64, size_mb), "exfat": max(64, size_mb)}
    size_bytes = sizes[fs] * 1024 * 1024
    with out_path.open("wb") as handle:
        handle.truncate(size_bytes)
    if fs == "exfat":
        subprocess.run(["mkfs.exfat", str(out_path)], check=True,
                       stdout=subprocess.DEVNULL)
    else:
        subprocess.run(["mkfs.fat", "-F", fs[3:], str(out_path)], check=True,
                       stdout=subprocess.DEVNULL)
    if fs == "exfat":
        img = bytearray(out_path.read_bytes())
        write_exfat_file(img, target, package_path.read_bytes())
        out_path.write_bytes(bytes(img))
    else:
        subprocess.run(["mcopy", "-o", "-i", str(out_path), str(package_path),
                        f"::{target}"], check=True)
    if fragment:
        fragment_file_in_place(out_path, target)
    return out_path


def _set_fat_entry(img, fat_start, fat_bits, cluster, value):
    if fat_bits == 32:
        struct.pack_into("<I", img, fat_start + cluster * 4, value & 0xFFFFFFFF)
    elif fat_bits == 16:
        struct.pack_into("<H", img, fat_start + cluster * 2, value)
    else:
        offset = fat_start + cluster * 3 // 2
        current = u16(img, offset)
        if cluster & 1:
            struct.pack_into("<H", img, offset, (current & 0x000F) | ((value & 0x0FFF) << 4))
        else:
            struct.pack_into("<H", img, offset, (current & 0xF000) | (value & 0x0FFF))


def fragment_file_in_place(image_path, target=DEFAULT_TARGET):
    """Relocate the kernel file's tail clusters to free space near the end
    of the volume so its FAT chain is non-contiguous (bootloader models
    that assume contiguity then read the wrong bytes)."""
    img = bytearray(image_path.read_bytes())
    was_no_fat = False
    if img[3:11] == b"EXFAT   ":
        bps = 1 << img[108]
        cluster_bytes = bps * (1 << img[109])
        fat_start = u32(img, 80) * bps
        heap_start = u32(img, 88) * bps
        cluster_count = u32(img, 92)
        root_cluster = u32(img, 96)

        def coff(cluster):
            return heap_start + (cluster - 2) * cluster_bytes

        # Find the target's stream-extension entry (to clear NoFatChain).
        stream_offset = None
        was_no_fat = False
        first_cluster = None
        chain = []
        cluster = root_cluster
        seen = set()
        entries = []
        while 2 <= cluster and cluster not in seen:
            seen.add(cluster)
            base = coff(cluster)
            entries += [(base + i, bytes(img[base + i:base + i + 32]))
                        for i in range(0, cluster_bytes, 32)]
            cluster = u32(img, fat_start + cluster * 4)
            if cluster >= 0xFFFFFFF8:
                break
        current = None
        for offset, entry in entries:
            if entry[0] == 0x00:
                break
            if not entry[0] & 0x80:
                current = None
                continue
            if entry[0] == 0x85:
                current = {"parts": [], "need": 0, "stream": None}
            elif entry[0] == 0xC0 and current is not None:
                current["stream"] = offset
                current["first"] = u32(entry, 20)
                current["size"] = u64(entry, 24)
                current["no_fat"] = bool(entry[1] & 0x02)
            elif entry[0] == 0xC1 and current is not None:
                current["need"] = entry[3]
                current["parts"].append(entry[4:34].decode(
                    "utf-16le", errors="replace").split("\x00", 1)[0])
                name = "".join(current["parts"])[:current["need"]]
                if name.lower() == target.lower() and current.get("stream") is not None:
                    stream_offset = current["stream"]
                    first_cluster = current["first"]
                    size = current["size"]
                    if current["no_fat"]:
                        was_no_fat = True
                        img[stream_offset + 1] &= ~0x02
                        count = (size + cluster_bytes - 1) // cluster_bytes
                        chain = list(range(first_cluster, first_cluster + count))
                    break
        if stream_offset is None:
            raise ValueError("fragment: exFAT stream entry not found")
        fat_bits = 32
        eoc = 0xFFFFFFFF
    else:
        bps = u16(img, 11)
        spc = img[13]
        reserved = u16(img, 14)
        nfats = img[16]
        root_entries = u16(img, 17)
        fat_size = u16(img, 22) or u32(img, 36)
        total = u16(img, 19) or u32(img, 32)
        root_sectors = (root_entries * 32 + bps - 1) // bps
        data_sectors = total - (reserved + nfats * fat_size + root_sectors)
        cluster_count = data_sectors // spc
        fat_bits = 32 if cluster_count >= 65525 else (16 if cluster_count >= 4085 else 12)
        fat_start = reserved * bps
        data_start = (reserved + nfats * fat_size + root_sectors) * bps
        cluster_bytes = spc * bps

        def coff(cluster):
            return data_start + (cluster - 2) * cluster_bytes

        extracted = extract_fat(bytes(img), target)
        chain = extracted["chain"]
        eoc = {12: 0x0FFF, 16: 0xFFFF, 32: 0x0FFFFFFF}[fat_bits]

    half = len(chain) // 2
    if half < 1:
        raise ValueError("fragment: file too small to fragment")
    in_use = set(chain)
    if img[3:11] == b"EXFAT   ":
        in_use = set(chain)
        free = [c for c in range(2, cluster_count + 2)
                if u32(img, fat_start + c * 4) == 0 and c not in in_use]
    else:
        free = [c for c in range(2, cluster_count + 2)
                if fat_entry(img, fat_start, fat_bits, c) == 0 and c not in in_use]
    free = [c for c in free if coff(c) + cluster_bytes <= ROM_LIMIT]
    if len(free) < len(chain) - half:
        raise ValueError("fragment: not enough free clusters in ROM window")
    moved = free[:(len(chain) - half)]
    for old, new in zip(chain[half:], moved):
        img[coff(new):coff(new) + cluster_bytes] = img[coff(old):coff(old) + cluster_bytes]
    if was_no_fat:
        # Retained head clusters had no FAT links under NoFatChain; write them.
        for index in range(half - 1):
            _set_fat_entry(img, fat_start, fat_bits, chain[index], chain[index + 1])
    _set_fat_entry(img, fat_start, fat_bits, chain[half - 1], moved[0])
    for index, cluster in enumerate(moved):
        _set_fat_entry(img, fat_start, fat_bits, cluster,
                       moved[index + 1] if index + 1 < len(moved) else eoc)
    for cluster in chain[half:]:
        _set_fat_entry(img, fat_start, fat_bits, cluster, 0)
    image_path.write_bytes(bytes(img))


def pack_fault_word(sd_mode=0, sd_param=0, flags=0):
    """Pack the SAIR fault-configuration word (metadata u32[5])."""
    return (sd_mode & 0xF) | ((sd_param & 0xFFF) << 4) | ((flags & 0xFF) << 16)


def canary_magenta_count(png_path):
    """Count pure-magenta pixels in a capture (canary violation marker)."""
    from PIL import Image
    pixels = Image.open(png_path).convert('RGB')
    return sum(1 for px in pixels.getdata() if px == (255, 0, 255))


def make_populated_sd_image(fs, size_mb, package_path, target, fragment,
                            out_path, *, rom_count=150, settings=None,
                            recent=None, favourite=None, artwork_files=(),
                            rom_seed=b'', work_dir=None):
    """SD image with the kernel package plus a populated ROM/artwork tree.

    Dummy ROMs carry varied sizes/extensions so directory listing,
    artwork lookup, fragmentation and boot-time browser loading are
    exercised under the harness memory canaries. ``artwork_files`` is an
    iterable of (source_path, card_destination) pairs copied with mcopy
    (FAT volumes; exFAT uses the single-file writer fallback only for
    the package itself, so populated images are FAT12/16/32)."""
    make_sd_image(fs, size_mb, package_path, target, fragment, out_path)
    work = Path(work_dir) if work_dir else out_path.with_suffix('.work')
    work.mkdir(parents=True, exist_ok=True)
    for directory in ('::/SYSTEM', '::/ROMS', '::/SAVER'):
        subprocess.run(['mmd', '-o', '-i', str(out_path), directory],
                       check=False, capture_output=True)
    seed = rom_seed or package_path.read_bytes()[:512]
    for i in range(rom_count):
        size = 8192 + (i * 997) % 49152
        data = bytes(seed[:512]).ljust(512, b'\0')
        filler = bytes((i + j) & 0xFF for j in range(max(0, size - 512)))
        path = work / f'GAME{i:03d}.GBA'
        path.write_bytes((data + filler)[:size])
        subprocess.run(['mcopy', '-o', '-i', str(out_path), str(path),
                        f'::/ROMS/{path.name}'], check=True,
                       capture_output=True)
    for name, content in (('SETTINGS.TXT', settings),
                          ('RECENT.TXT', recent),
                          ('FAVOURITE.TXT', favourite)):
        if content is not None:
            staged = work / name
            staged.write_bytes(content)
            subprocess.run(['mcopy', '-o', '-i', str(out_path), str(staged),
                            f'::/SYSTEM/{name}'], check=True,
                           capture_output=True)
    for src, dest in artwork_files:
        subprocess.run(['mcopy', '-o', '-i', str(out_path), str(src), dest],
                       check=True, capture_output=True)
    return out_path


def assemble_boot_rom(rom_bytes, sd_image, packed_meta, key_script,
                      fault_word=0):
    """Pad a payload(+assets) ROM image and append SAIR metadata + SD image."""
    if len(rom_bytes) > CARD_OFFSET - 24:
        raise ValueError("ROM image overlaps the embedded SD image")
    image = sd_image.read_bytes()
    if len(image) % SECTOR:
        raise ValueError("SD image must contain whole 512-byte sectors")
    total_sectors = len(image) // SECTOR
    limit = ROM_LIMIT - CARD_OFFSET
    embedded = image[:limit]
    if len(image) > limit and image[limit:].strip(b"\0"):
        raise ValueError("nonzero SD image data exceeds the fixture ROM window")
    image_sectors = (len(embedded.rstrip(b"\0")) + SECTOR - 1) // SECTOR
    metadata = struct.pack("<4s5I", b"SAIR", total_sectors, image_sectors,
                           packed_meta, key_script, fault_word)
    rom = rom_bytes.ljust(CARD_OFFSET - len(metadata), b"\0") + metadata
    rom += embedded[:image_sectors * SECTOR]
    return rom


def capture_rom(rom_path, out_path, settle):
    """Run the ROM in mGBA (Xvfb SDL) and grab the settled 240x160 frame."""
    import os
    import time
    env = dict(os.environ)
    env["SDL_AUDIODRIVER"] = "dummy"
    env["SDL_VIDEODRIVER"] = "x11"
    proc = subprocess.Popen(
        [os.environ.get("MGBA_BIN", "/usr/games/mgba"), "-1", str(rom_path)],
        env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        def find_window():
            try:
                wins = subprocess.check_output(
                    ["xdotool", "search", "--onlyvisible", "--pid", str(proc.pid)],
                    text=True).split()
            except subprocess.CalledProcessError:
                return None
            for window in wins:
                try:
                    fields = dict(line.split("=", 1) for line in
                                  subprocess.check_output(
                                      ["xdotool", "getwindowgeometry", "--shell", window],
                                      text=True).splitlines())
                except Exception:
                    continue
                if (int(fields["WIDTH"]), int(fields["HEIGHT"])) == (240, 160):
                    return int(fields["X"]), int(fields["Y"])
            return None

        geom = None
        deadline = time.monotonic() + 20
        while time.monotonic() < deadline and geom is None:
            geom = find_window()
            if geom is None:
                time.sleep(0.1)
        if geom is None:
            raise SystemExit("240x160 mgba window not found (run under xvfb-run)")
        time.sleep(settle)
        last_error = None
        for _attempt in range(3):
            try:
                x, y = geom
                img = ImageGrab.grab(bbox=(x, y, x + 240, y + 160),
                                     xdisplay=os.environ.get("DISPLAY"))
                img.convert("RGB").save(out_path)
                print(f"captured {out_path}")
                return
            except Exception as error:  # window moved/vanished mid-grab
                last_error = error
                time.sleep(1)
                geom = find_window()
                if geom is None:
                    raise SystemExit(f"window grab failed: {last_error}")
        raise SystemExit(f"window grab failed: {last_error}")
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait(timeout=5)
