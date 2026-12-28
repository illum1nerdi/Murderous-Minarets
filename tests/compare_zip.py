"""Packs made-up files in many ways and checks that build/zip_check unpacks them, then damages
the zips at random and checks that it notices without crashing. Needs no ROM.

    python tests/compare_zip.py build/zip_check [damaged zips to try]
"""
import io, os, random, struct, subprocess, sys, tempfile, zipfile, zlib

ROUND = 200

def contents(rng):
    words = [rng.randbytes(rng.randint(2, 40)) for _ in range(50)]
    return {
        "empty": b"", "one": b"x", "zeros": bytes(131088), "noise": rng.randbytes(131088),
        "repeats": b"".join(rng.choice(words) for _ in range(6000)),
        "far": (block := rng.randbytes(32000)) + block + block[:9000],
        "skewed": bytes(min(255, int(rng.expovariate(0.05))) for _ in range(90000)),
        "folder/T\u00fcrme.nes": rng.randbytes(50) * 300,
    }

def pack(files, method, level=None, before=b"", comment=b"", strategy=None):
    out = io.BytesIO()
    out.write(before)
    with zipfile.ZipFile(out, "a" if before else "w", method, compresslevel=level) as z:
        z.comment = comment
        real = zipfile._get_compressor
        if strategy is not None:
            zipfile._get_compressor = lambda *a: zlib.compressobj(9, zlib.DEFLATED, -15, 9, strategy)
        try:
            for name, data in files.items():
                z.writestr(name, data)
        finally:
            zipfile._get_compressor = real
    return out.getvalue()

def run(exe, folder, zips):
    paths = []
    for i, data in enumerate(zips):
        paths.append(os.path.join(folder, f"{i}.zip"))
        with open(paths[-1], "wb") as f:
            f.write(data)
    done = subprocess.run([exe, *paths], capture_output=True, timeout=300)
    assert done.returncode == 0, f"ended with {done.returncode}: {done.stderr[-2000:]}"
    return done.stdout.replace(b"\r\n", b"\n")

def main():
    exe, tries = os.path.abspath(sys.argv[1]), int(sys.argv[2]) if len(sys.argv) > 2 else 4000
    rng = random.Random(1)
    files = contents(rng)
    expected = b"zip\n" + b"".join(f" {n} {len(d)} ok\n".encode() for n, d in files.items())
    ways = [dict(method=zipfile.ZIP_STORED), dict(method=zipfile.ZIP_STORED, before=b"in front" * 9, comment=b"PK\5\6 at the end" * 5)]
    ways += [dict(method=zipfile.ZIP_DEFLATED, level=n) for n in range(10)]
    ways += [dict(method=zipfile.ZIP_DEFLATED, strategy=s) for s in (zlib.Z_FIXED, zlib.Z_HUFFMAN_ONLY, zlib.Z_RLE, zlib.Z_FILTERED)]
    with tempfile.TemporaryDirectory() as folder:
        for way in ways:
            got = run(exe, folder, [pack(files, **way)])
            assert got == expected, f"{way}\n{got.decode()}"
        for method in (zipfile.ZIP_BZIP2, zipfile.ZIP_LZMA):
            assert run(exe, folder, [pack({"a": b"x" * 99}, method)]) == b"zip\n a 99 unknown\n"
        locked = bytearray(pack({"a": b"x" * 99}, zipfile.ZIP_DEFLATED))
        locked[locked.index(b"PK\1\2") + 8] |= 1
        assert run(exe, folder, [locked]) == b"zip\n a 99 locked\n"
        assert run(exe, folder, [b"", b"PK\3\4", b"hello" * 99]) == b"no zip\n" * 3
        assert run(exe, folder, [pack({}, zipfile.ZIP_STORED)]) == b"zip\n"
        print(len(ways), "ways of packing unpacked")

        small = {n: d[:3000] for n, d in files.items()}
        whole = [pack(small, zipfile.ZIP_DEFLATED, 9), pack(small, zipfile.ZIP_DEFLATED, strategy=zlib.Z_FIXED), pack(small, zipfile.ZIP_STORED)]
        for start in range(0, tries, ROUND):
            damaged = []
            for _ in range(ROUND):
                data = bytearray(rng.choice(whole))
                for _ in range(rng.choice((1, 1, 2, 10))):
                    data[rng.randrange(len(data))] = rng.choice((0, 255, rng.randrange(256)))
                if rng.random() < 0.2:
                    del data[rng.randrange(len(data)):]
                damaged.append(data)
            run(exe, folder, damaged)
        print(tries, "damaged zips survived")

main()
