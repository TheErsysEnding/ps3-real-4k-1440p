import hashlib
import os
import shutil
import struct
import subprocess
import sys
import tempfile

PROJ = os.path.dirname(os.path.abspath(__file__))
ASSETS = os.path.join(PROJ, "pkg_assets")
BUILD = os.path.join(PROJ, "build")
STAGE = os.path.join(BUILD, "pkg-stage")
OUT_PKG = os.path.join(BUILD, "TEE-4K-1440p-Patcher.pkg")
OUT_SPRX = os.path.join(BUILD, "tee_hires_boot.sprx")
CONTENT_ID = "HB0001-TEEH00001_00-TEEHIRES00000001"

SCE_PS3_ROOT = os.environ.get("SCE_PS3_ROOT", r"C:\usr\local\cell")
PS3_DEV_ROOT = os.environ.get("PS3_DEV_ROOT", r"C:\ps3-dev")
GCC = os.path.join(SCE_PS3_ROOT, r"host-win32\ppu\bin\ppu-lv2-gcc.exe")
PRX_STRIP = os.path.join(SCE_PS3_ROOT, r"host-win32\bin\ppu-lv2-prx-strip.exe")
MAKE_FSELF = os.path.join(SCE_PS3_ROOT, r"host-win32\bin\make_fself_npdrm.exe")
MAKE_PKG = os.path.join(SCE_PS3_ROOT, r"host-win32\bin\make_package_npdrm.exe")
SCETOOL_DIR = os.path.join(PS3_DEV_ROOT, r"tools\scetool")
SCETOOL = os.path.join(SCETOOL_DIR, "scetool.exe")

os.makedirs(BUILD, exist_ok=True)
elf_path = os.path.join(BUILD, "tee_hires_patcher.ppu.elf")
obj_path = os.path.join(BUILD, "main.o")
prx_obj_path = os.path.join(BUILD, "boot_plugin.o")
prx_path = os.path.join(BUILD, "tee_hires_boot.ppu.prx")
sprx_path = os.path.join(BUILD, "tee_hires_boot.sprx")

def run(cmd, cwd=None, label=""):
    print(f"[*] {label}...")
    r = subprocess.run(cmd, cwd=cwd, capture_output=True)
    out = r.stdout.decode("cp1252", errors="replace").strip()
    err = r.stderr.decode("cp1252", errors="replace").strip()
    if out:
        print(out)
    if err:
        print(err)
    if r.returncode != 0:
        print(f"[!] {label} FAILED (rc={r.returncode})")
        sys.exit(r.returncode)

def pkg_debug_xcrypt(qa_digest: bytes, data: bytes) -> bytearray:
    out = bytearray(data)
    sched = bytearray(64)
    sched[0:8] = qa_digest[0:8]
    sched[8:16] = qa_digest[0:8]
    sched[16:24] = qa_digest[8:16]
    sched[24:32] = qa_digest[8:16]
    n = len(out)
    for blk in range(0, n, 16):
        struct.pack_into(">Q", sched, 0x38, blk // 16)
        ks = hashlib.sha1(sched).digest()[:16]
        end = min(16, n - blk)
        for j in range(end):
            out[blk + j] ^= ks[j]
    return out

def align16(v: int) -> int:
    return (v + 15) & ~15

def build_vsh_pkg_from_sony_template(template_pkg: bytes, signed_eboot: bytes, signed_sprx: bytes, out_path: str):
    magic, rev, typ, meta_off, meta_cnt, meta_sz, item_cnt, tot_sz, data_off, data_sz = struct.unpack(
        ">IHHIIIIQQQ", template_pkg[:48]
    )
    assert magic == 0x7F504B47 and rev == 0x0000 and typ == 0x0001
    qa = template_pkg[0x60:0x70]

    plain = bytes(pkg_debug_xcrypt(qa, template_pkg[data_off : data_off + data_sz]))
    items = []
    got_eboot = False
    for i in range(item_cnt):
        no, ns, fo, fs, ft, pad = struct.unpack(">IIQQII", plain[i * 32 : (i + 1) * 32])
        name = plain[no : no + ns]
        body = plain[fo : fo + fs]
        if name == b"USRDIR/EBOOT.BIN":
            body = signed_eboot
            ft = 0x80000001  # NPDRM SELF + Overwrite
            got_eboot = True
        items.append((name, body, ft, pad))
    assert got_eboot, "Missing USRDIR/EBOOT.BIN in template!"
    # Append our signed VSH Auto-Boot plugin as raw file (extracted verbatim to /dev_hdd0/game/TEEH00001/USRDIR/)
    items.append((b"USRDIR/tee_hires_boot.sprx", signed_sprx, 0x80000003, 0))
    new_item_cnt = len(items)

    table_size = new_item_cnt * 32
    names_blob = bytearray()
    name_offsets = []
    cur = table_size
    for name, _, _, _ in items:
        name_offsets.append(cur)
        padded_len = align16(len(name))
        names_blob.extend(name)
        names_blob.extend(b"\x00" * (padded_len - len(name)))
        cur += padded_len

    bodies_blob = bytearray()
    file_offsets = []
    for _, body, _, _ in items:
        file_offsets.append(cur)
        if len(body) > 0:
            padded_len = align16(len(body))
            bodies_blob.extend(body)
            bodies_blob.extend(b"\x00" * (padded_len - len(body)))
            cur += padded_len

    new_table = bytearray()
    for i, (name, body, ft, pad) in enumerate(items):
        new_table.extend(struct.pack(">IIQQII", name_offsets[i], len(name), file_offsets[i], len(body), ft, pad))

    new_plain = bytes(new_table) + bytes(names_blob) + bytes(bodies_blob)
    assert len(new_plain) == cur and (len(new_plain) % 16 == 0)

    new_data_sz = len(new_plain)
    tail_len = 0x60
    new_tot_sz = data_off + new_data_sz + tail_len

    hdr = bytearray(template_pkg[:data_off])
    struct.pack_into(">I", hdr, 0x14, new_item_cnt)
    struct.pack_into(">Q", hdr, 0x18, new_tot_sz)
    struct.pack_into(">Q", hdr, 0x28, new_data_sz)

    pos = meta_off
    meta_body_end = data_off - 0x40
    found_pkg_sz = False
    while pos + 8 <= meta_body_end:
        mtype, mlen = struct.unpack(">II", hdr[pos : pos + 8])
        if mtype == 4 and mlen == 8:
            struct.pack_into(">Q", hdr, pos + 8, new_data_sz)
            found_pkg_sz = True
        pos += 8 + mlen
    assert found_pkg_sz

    hdr[0x80:0x90] = hashlib.sha1(bytes(hdr[0x00:0x80])).digest()[3:19]
    hdr[meta_body_end : meta_body_end + 16] = hashlib.sha1(bytes(hdr[meta_off:meta_body_end])).digest()[3:19]

    new_enc = bytes(pkg_debug_xcrypt(qa, new_plain))
    body_without_tail = bytes(hdr) + new_enc
    tail = bytearray(template_pkg[-tail_len:])
    tail[0:16] = hashlib.sha1(body_without_tail).digest()[3:19]
    tail[-16:] = b"\x00" * 16

    final_pkg = body_without_tail + bytes(tail)
    assert len(final_pkg) == new_tot_sz
    with open(out_path, "wb") as f:
        f.write(final_pkg)

    verify_pkg(final_pkg, signed_eboot, signed_sprx)

def verify_pkg(raw: bytes, expected_eboot: bytes, expected_sprx: bytes):
    magic, rev, typ, mo, mc, ms, ic, ts, do, ds = struct.unpack(">IHHIIIIQQQ", raw[:48])
    assert magic == 0x7F504B47 and rev == 0 and typ == 1
    assert ts == len(raw) and do + ds + 0x60 == len(raw)
    assert raw[0x80:0x90] == hashlib.sha1(raw[:0x80]).digest()[3:19]
    assert raw[do - 0x40 : do - 0x30] == hashlib.sha1(raw[mo : do - 0x40]).digest()[3:19]
    assert raw[-0x60:-0x50] == hashlib.sha1(raw[:-0x60]).digest()[3:19]
    dec = bytes(pkg_debug_xcrypt(raw[0x60:0x70], raw[do : do + ds]))
    found = {}
    for i in range(ic):
        no, ns, fo, fs, ft, pad = struct.unpack(">IIQQII", dec[i * 32 : (i + 1) * 32])
        nm = dec[no : no + ns].decode("ascii")
        found[nm] = (fs, ft, dec[fo : fo + fs])
        print(f"    [verify] {nm:28s} size={fs:7d}  type=0x{ft:08X}")
    assert found["USRDIR/EBOOT.BIN"][2] == expected_eboot and expected_eboot[:4] == b"SCE\x00"
    assert found["USRDIR/tee_hires_boot.sprx"][2] == expected_sprx and expected_sprx[:4] == b"SCE\x00"
    print("[+] PKG v1.20 roundtrip verification PASSED 100% (all 3 SHA-1 digests + EBOOT.BIN + tee_hires_boot.sprx)!")

# ---- A. Build VSH Auto-Boot Plugin (tee_hires_boot.sprx) ----
run([
    GCC, "-c", "-O2", "-Wall", "-Wextra",
    "-DSN_TARGET_PS3", "-DNDEBUG", "-D__GCC__",
    f"-I{PROJ}",
    f"-I{os.path.join(PS3_DEV_ROOT, 'libs', 'simple-lib-plugin', 'include')}",
    f"-I{os.path.join(PS3_DEV_ROOT, 'libs', 'simple-lib-core', 'include')}",
    f"-I{os.path.join(SCE_PS3_ROOT, 'target', 'ppu', 'include')}",
    f"-I{os.path.join(SCE_PS3_ROOT, 'target', 'common', 'include')}",
    os.path.join(PROJ, "boot_plugin.c"),
    "-o", prx_obj_path,
], label="Compile boot_plugin.c (VSH PRX)")

run([
    GCC, "-mprx", "-zgenprx", "-zgenstub", "-Wl,--strip-unused-data",
    prx_obj_path,
    os.path.join(PS3_DEV_ROOT, "libs", "libvshmain_export_stub.a"),
    os.path.join(PS3_DEV_ROOT, "libs", "libvshtask_export_stub.a"),
    "-lfs_stub", "-llv2_stub", "-lc_stub",
    "-o", prx_path,
], label="Link tee_hires_boot.ppu.prx")

run([PRX_STRIP, "--strip-debug", "--strip-section-header", prx_path], label="Strip PRX")

run([
    SCETOOL,
    "-0", "SELF", "-1", "TRUE", "-s", "FALSE", "-2", "0A",
    "-3", "1070000052000001", "-4", "01000002", "-5", "APP",
    "-6", "0003004000000000", "-A", "0001000000000000",
    "--self-ctrl-flags", "4000000000000000000000000000000000000000000000000000000000000002",
    "-e", prx_path, sprx_path,
], cwd=SCETOOL_DIR, label="Sign tee_hires_boot.sprx (scetool)")
signed_sprx_bytes = open(sprx_path, "rb").read()
shutil.copy2(sprx_path, OUT_SPRX)
print(f"[+] Built VSH Auto-Boot Plugin: {OUT_SPRX} ({len(signed_sprx_bytes):,} bytes)")

# ---- B. Build GUI App (main.c -> EBOOT.BIN) ----
run([
    GCC, "-c", "-O2", "-Wall", "-Wextra",
    "-DSN_TARGET_PS3", "-DNDEBUG", "-D__GCC__",
    f"-I{PROJ}",
    f"-I{os.path.join(PS3_DEV_ROOT, 'libs', 'simple-lib-app', 'include')}",
    f"-I{os.path.join(PS3_DEV_ROOT, 'libs', 'simple-lib-core', 'include')}",
    f"-I{os.path.join(SCE_PS3_ROOT, 'target', 'ppu', 'include')}",
    f"-I{os.path.join(SCE_PS3_ROOT, 'target', 'common', 'include')}",
    os.path.join(PROJ, "main.c"),
    "-o", obj_path,
], label="Compile main.c (GUI App)")

run([
    GCC, obj_path,
    os.path.join(PS3_DEV_ROOT, "apps", "yo-player", "obj", "src_assets_manrope-regular.o"),
    os.path.join(PS3_DEV_ROOT, "apps", "yo-player", "obj", "src_assets_manrope-semibold.o"),
    os.path.join(PS3_DEV_ROOT, "apps", "yo-player", "obj", "src_assets_manrope-bold.o"),
    f"-L{os.path.join(PS3_DEV_ROOT, 'libs', 'simple-lib-app', 'bin', 'Release')}", "-lsimple-lib-app",
    f"-L{os.path.join(PS3_DEV_ROOT, 'libs', 'simple-lib-core', 'bin', 'Release')}", "-lsimple-lib-core",
    "-lsysmodule_stub", "-lsysutil_stub", "-lsysutil_game_stub",
    "-lgcm_cmd", "-lgcm_sys_stub", "-lresc_stub", "-lio_stub",
    "-lpngdec_stub", "-ljpgdec_stub", "-lfs_stub",
    "-lfont_stub", "-lfontFT_stub", "-lfreetype_stub",
    "-lrtc_stub", "-lnet_stub", "-lnetctl_stub", "-llv2_stub",
    "-lm", "-Wl,--strip-unused-data",
    "-o", elf_path,
], label="Link PPU ELF")
print(f"[+] ELF size: {os.path.getsize(elf_path):,} bytes")

signed_eboot_path = os.path.join(BUILD, "EBOOT_VSH.BIN")
run([
    SCETOOL,
    "-0", "SELF", "-5", "NPDRM", "-1", "TRUE", "-s", "FALSE", "-7", "TRUE",
    "-2", "1", "-6", "0003004000000000", "-A", "0001000000000000",
    "-3", "1010000001000003", "-4", "01000002",
    "--self-ctrl-flags", "4000000000000000000000000000000000000000000000000000000000000002",
    "--self-cap-flags", "00000000000000000000000000000000000000000000003B0000000100042000",
    "--np-license-type=FREE", "--np-app-type=EXEC", "--np-real-fname=EBOOT.BIN",
    f"--np-content-id={CONTENT_ID}",
    "-e", elf_path, signed_eboot_path,
], cwd=SCETOOL_DIR, label="Sign VSH-privileged EBOOT.BIN (scetool)")
signed_eboot_bytes = open(signed_eboot_path, "rb").read()
print(f"[+] Signed VSH EBOOT.BIN: {len(signed_eboot_bytes):,} bytes")

# ---- C. Package Sony Debug PKG template + inject signed EBOOT.BIN & tee_hires_boot.sprx ----
if os.path.exists(STAGE):
    shutil.rmtree(STAGE)
os.makedirs(os.path.join(STAGE, "USRDIR"), exist_ok=True)
tmp_dir = tempfile.mkdtemp(prefix="ps3pkg_")
try:
    shutil.copy2(os.path.join(ASSETS, "PARAM.SFO"), os.path.join(STAGE, "PARAM.SFO"))
    shutil.copy2(os.path.join(ASSETS, "ICON0.PNG"), os.path.join(STAGE, "ICON0.PNG"))
    shutil.copy2(os.path.join(ASSETS, "PIC1.PNG"), os.path.join(STAGE, "PIC1.PNG"))
    run([MAKE_FSELF, elf_path, os.path.join(STAGE, "USRDIR", "EBOOT.BIN")], label="Build temp FSELF for Sony PKG template")

    conf_path = os.path.join(tmp_dir, "pkg.conf")
    with open(conf_path, "w") as f:
        f.write(f"Content_ID = {CONTENT_ID}\n")
        f.write("K_licensee = 0x00000000000000000000000000000000\n")
        f.write("DRM_Type = Free\n")
        f.write("Content_Type = GameExec\n")
        f.write("PackageVersion = 01.00\n")

    run([MAKE_PKG, "-o", tmp_dir, conf_path, STAGE], label="Build Sony Debug PKG template")
    tpl_pkgs = [os.path.join(tmp_dir, fn) for fn in os.listdir(tmp_dir) if fn.endswith(".pkg")]
    assert len(tpl_pkgs) == 1
    tpl_bytes = open(tpl_pkgs[0], "rb").read()

    print("[*] Injecting VSH EBOOT.BIN + tee_hires_boot.sprx & re-sealing Sony Debug PKG...")
    build_vsh_pkg_from_sony_template(tpl_bytes, signed_eboot_bytes, signed_sprx_bytes, OUT_PKG)
    print(f"[+] SUCCESS! Built {OUT_PKG} ({os.path.getsize(OUT_PKG):,} bytes)")
finally:
    shutil.rmtree(tmp_dir, ignore_errors=True)
