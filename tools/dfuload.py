#!/usr/bin/env python3
"""Flash a Miniware LA104 / DS203 / DS213 through its DFU disk.

Python port of tools/dfuload from github.com/gabonator/LA104.

  1. Power on the unit with the first button held (DFU mode).
  2. Unmount the DFU disk if the OS mounted it.
  3. sudo ./dfuload.py /dev/sdX cp system_la104.hex
     Windows, in an Administrator prompt: python dfuload.py D: cp system_la104.hex

The device is a small FAT12 disk labelled "DFU V...". The firmware file is
written raw at offset 0xF000 and a directory entry A.HEX is added.
"""
import os
import struct
import sys
import time

SECTOR = 512
DATA_OFFSET = 0xF000
DIRENT = 32


def win_lock(fd):
    """Windows: lock and dismount the volume, else raw writes are refused."""
    import ctypes
    import msvcrt
    h = msvcrt.get_osfhandle(fd)
    n = ctypes.c_ulong(0)
    for code, name in ((0x00090018, "lock"), (0x00090020, "dismount")):
        if not ctypes.windll.kernel32.DeviceIoControl(
                h, code, None, 0, None, 0, ctypes.byref(n), None):
            raise SystemExit("Cannot %s the volume. Close Explorer windows "
                             "and programs using the drive." % name)


def open_disk(path, tries=50):
    flags = os.O_RDWR | getattr(os, "O_BINARY", 0)
    if os.name == "nt" and len(path) == 2 and path[1] == ":":
        path = "\\\\.\\" + path.upper()           # D: -> \\.\D:
    err = None
    for _ in range(tries):                     # the unit may reconnect at times
        try:
            fd = os.open(path, flags)
            if os.name == "nt" and path.startswith("\\\\.\\"):
                win_lock(fd)
            return fd
        except OSError as e:
            err = e
            time.sleep(0.05)
    raise SystemExit("Failed to open '%s': %s" % (path, err))


def read_at(fd, off, size):
    """Read size bytes at off, using whole sectors (needed on Windows)."""
    start = off - off % SECTOR
    end = -(-(off + size) // SECTOR) * SECTOR
    os.lseek(fd, start, os.SEEK_SET)
    buf = b""
    while len(buf) < end - start:
        chunk = os.read(fd, end - start - len(buf))
        if not chunk:
            break
        buf += chunk
    if len(buf) < end - start:
        raise IOError("short read at 0x%x" % off)
    return buf[off - start:off - start + size]


def write_at(fd, off, data):
    """Write data at off, keeping the other bytes of the touched sectors."""
    start = off - off % SECTOR
    end = -(-(off + len(data)) // SECTOR) * SECTOR
    buf = bytearray(read_at(fd, start, end - start))
    buf[off - start:off - start + len(data)] = data
    os.lseek(fd, start, os.SEEK_SET)
    if os.write(fd, bytes(buf)) != len(buf):
        raise IOError("short write at 0x%x" % off)


def check_bootsector(fd):
    s = read_at(fd, 0, SECTOR)
    if not (s[0] == 0xE9 or (s[0] == 0xEB and s[2] == 0x90)):
        print("illegal boot sector jump inst: %02x%02x%02x" % tuple(s[:3]),
              file=sys.stderr)
        return None
    if s[510:512] != b"\x55\xaa":
        print("Ignoring wrong boot sector signature %02x%02x" % (s[510], s[511]),
              file=sys.stderr)
    print("OemName: %s" % s[3:11].decode("ascii", "replace"))
    # BPB at offset 11: bytes/sector, sectors/cluster, reserved, FATs,
    # root entries, total sectors, media, sectors/FAT
    bps, spc, res, fats, rootents, sectors, media, fatsecs = struct.unpack_from(
        "<HBHBHHBH", s, 11)
    return dict(bps=bps, spc=spc, res=res, fats=fats, rootents=rootents,
                sectors=sectors, fatsecs=fatsecs)


def root_dir_addr(bpb):
    return bpb["bps"] * (bpb["res"] + bpb["fats"] * bpb["fatsecs"])


def check_compatibility(fd, bpb):
    if not bpb:
        print("Device identification failed", file=sys.stderr)
        return False
    if bpb["bps"] != 512 or bpb["spc"] != 1 or bpb["sectors"] not in (4096, 1024):
        print("Bytes per sector: %d, sectors per cluster: %d, sectors: %d\n"
              "Incompatible device" % (bpb["bps"], bpb["spc"], bpb["sectors"]),
              file=sys.stderr)
        return False
    label = read_at(fd, root_dir_addr(bpb), DIRENT)[:8]
    if label[:5] in (b"DFU V", b"DFU_V"):
        return True
    print("Unsupported device label: %s" % label.decode("ascii", "replace"),
          file=sys.stderr)
    return False


def find_empty_dirent(fd, bpb):
    base = root_dir_addr(bpb)
    for i in range(bpb["rootents"]):
        off = base + i * DIRENT
        if read_at(fd, off, 1)[0] == 0x00:
            return off
    raise SystemExit("No empty directory entry")


def make_dirent():
    d = bytearray(DIRENT)
    d[0:8] = b"A       "
    d[8:11] = b"HEX"
    d[11] = 0x20                               # archive
    struct.pack_into("<H", d, 26, 1)           # start cluster
    return bytes(d)                            # size 0


def write_firmware(fd, path):
    with open(path, "rb") as f:
        data = f.read()
    step = 4 * SECTOR
    for i in range(0, len(data), step):
        write_at(fd, DATA_OFFSET + i, data[i:i + step])
        sys.stdout.write(".")
        sys.stdout.flush()
    print("\nFinished writing %d bytes" % len(data))


def main(argv):
    args = argv[1:]
    if len(args) < 2:
        print("Usage:\n\n  sudo ./dfuload.py /dev/sdX cp firmware.hex")
        return 1
    print("Opening: '%s' ..." % args[0])
    fd = open_disk(args[0])
    try:
        bpb = check_bootsector(fd)
        if args[1] == "cp" and len(args) == 3:
            if not check_compatibility(fd, bpb):
                return 1
            ofs = find_empty_dirent(fd, bpb)
            write_firmware(fd, args[2])
            write_at(fd, ofs, make_dirent())
            print("Updated direntry at %x" % ofs)
            print("Closing data Ok")
        else:
            print("Nothing to do.", file=sys.stderr)
    finally:
        os.close(fd)
        print("Closing disk Ok")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
