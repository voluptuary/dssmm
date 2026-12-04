"""SuperFW board size, identity and boot envelope checks."""
import hashlib
import struct

LIMITS = {'sd':512*1024,'lite':496*1024,'chis':2048*1024}
def check_size(board,size):
    if board not in LIMITS:raise ValueError(f'Unknown board: {board}')
    limit=LIMITS[board]
    if size<=0 or size>limit:raise ValueError(f'{board}: image {size} bytes exceeds/invalid for {limit}-byte budget')
    return {'firmware_bytes':size,'firmware_limit_bytes':limit,'firmware_headroom_bytes':limit-size}


VARIANTS = {"sd": b"SD\0\0", "lite": b"Lite", "chis": b"Chis"}


def require(condition, board, message):
    if not condition:
        raise ValueError(f"{board}: {message}")


def check_image(board, image):
    sizes = check_size(board, len(image))
    require(len(image) >= 512 and len(image) % 512 == 0, board, "invalid padded size")
    require(image[0xD0:0xD4] == VARIANTS[board], board, "wrong embedded board variant")
    require(image[0xD4:0xD8] == b"WRLD", board, "wrong firmware variant")
    require(image[0xF0:0x100] == b"SUPERFW~DAVIDGF\0", board, "firmware magic mismatch")
    require(struct.unpack_from("<I", image, 0xCC)[0] == len(image), board, "embedded size mismatch")
    require(image[0xB2] == 0x96 and (sum(image[0xA0:0xBE]) + 0x19) & 255 == 0,
            board, "invalid GBA header")
    for offset in (0, 0xC0):
        instruction, = struct.unpack_from("<I", image, offset)
        displacement = (instruction & 0xFFFFFF) << 2
        if displacement & 0x2000000:
            displacement -= 0x4000000
        target = offset + 8 + displacement
        require(instruction >> 24 == 0xEA and 0xC0 <= target < len(image),
                board, f"invalid boot branch at {offset:#x}")
    unsealed = image[:0xE0] + bytes(16) + image[0xF0:]
    require(hashlib.sha256(unsealed).digest()[:16] == image[0xE0:0xF0], board, "firmware seal mismatch")
    return sizes
