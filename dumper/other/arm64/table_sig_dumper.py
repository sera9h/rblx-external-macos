# very kowl signature tables dumper (arm64)

from pathlib import Path

# 8257 values w/ 12 bytes
SEED_SIZE = 99084
SEED_COUNT = 8257
OUT_PATH = Path(__file__).resolve().parents[3] / "backend/src/exps/executor/src/signer/tables/signatures_tables.h"

SEED_MAGIC = b"\x47\x59\x4d\x14\xd9\x2f\x89\x80\xd4\x2f\xb8\x40"

def idaSeed():
    import ida_bytes
    import ida_ida

    pattern = " ".join("%02x" % byte for byte in SEED_MAGIC)
    addr = ida_bytes.find_bytes(pattern, ida_ida.inf_get_min_ea())
    if addr == ida_ida.BADADDR:
        raise RuntimeError("couldnt find signature seed")

    data = ida_bytes.get_bytes(addr, SEED_SIZE)
    if not data or len(data) != SEED_SIZE:
        raise RuntimeError("couldnt read signature seed")
    return data

def fileSeed(path):
    with open(path, "rb") as f:
        data = f.read()
    if len(data) != SEED_SIZE:
        raise RuntimeError("seed file is %d bytes, expected %d" % (len(data), SEED_SIZE))
    return data

def parseSeed(blob):
    seed = []
    for t in range(SEED_COUNT):
        off = t * 12
        low = int.from_bytes(blob[off:off + 8], "little")
        high = int.from_bytes(blob[off + 8:off + 12], "little")
        seed.append(low | (high << 64))
    return seed


def pairBase():
    arr = [0] * 128
    v4 = 129
    p = 0
    for i in range(127, -1, -1):
        arr[p] = v4
        v4 += i
        p += 1
    return arr


def linearA(seed):
    out = [0] * 4096
    for idx in range(16):
        for val in range(256):
            acc = 0
            if val != 0:
                for bit in range(8):
                    if (val << bit) & 0x80:
                        acc ^= seed[1 + 8 * idx + bit]
            out[idx * 256 + val] = acc
    return out

def linearB(seed, arr):
    out = [0] * 4096
    for i in range(16):
        for j in range(256):
            acc = 0
            if j != 0:
                v6 = 0
                v8 = 1
                while True:
                    if ((j << v6) & 0x80) and v6 <= 6:
                        v9 = 0
                        while True:
                            if (j << (v8 + v9)) & 0x80:
                                acc ^= seed[v9 + arr[(8 * i) | v6]]
                            v9 += 1
                            if v6 + v9 == 7:
                                break
                    v6 += 1
                    v8 += 1
                    if v6 == 8:
                        break
            out[i * 256 + j] = acc
    return out


def quadratic(seed, arr):
    out = [0] * 245760
    for i in range(1, 16):
        v7_base = 8 * i - 1
        for k in range(i):
            pair_index = i - 1 + 15 * k - (k * (k + 1)) // 2
            v7 = v7_base - 8 * k
            v5 = 128 * k
            for bit in range(8):
                v11 = v7 + bit
                for val in range(256):
                    acc = 0
                    if val != 0:
                        v16 = v11
                        v15 = v5
                        for b in range(8):
                            if (val << b) & 0x80:
                                acc ^= seed[v16 + arr[v15 // 16]]
                            v16 -= 1
                            v15 += 16
                    out[(pair_index * 8 + bit) * 256 + val] = acc
    return out

def bytes16(value):
    return value.to_bytes(16, "little")


def writeArray(lines, name, values, size=False): # ugly asf
    data = bytearray()
    indent = "    "

    for value in values:
        data.extend(bytes16(value))

    lines.append(f"{indent}inline constexpr std::uint8_t {name}[] = {{")
    for off in range(0, len(data), 16):
        row = ", ".join(
            f"0x{byte:02x}" for byte in data[off:off + 16]
        )
        lines.append(indent + row + ",")

    lines.append(f"{indent}}};")
    if size:
        lines.append(
            f"{indent}inline constexpr std::size_t  {name}_size = sizeof({name});"
        )
    lines.append("")

def makeTables(seed_blob, out_path):
    seed = parseSeed(seed_blob)
    arr = pairBase()

    constant = [seed[0]]
    linear_a = linearA(seed)
    linear_b = linearB(seed, arr)
    table = quadratic(seed, arr)

    lines = [
        "#pragma once",
        "",
        "#include <cstddef>",
        "#include <cstdint>",
        "",
        "namespace signing::detail::embedded",
        "{",
    ]
    writeArray(lines, "signature_constant", constant, size=True)
    writeArray(lines, "signature_linear_a", linear_a)
    writeArray(lines, "signature_linear_b", linear_b)
    writeArray(lines, "signature_quadratic", table)
    lines.append("}")
    lines.append("")

    with open(out_path, "w") as f:
        f.write("\n".join(lines))
    print("wrote %s (constant=1 linear_a=%d linear_b=%d quadratic=%d)"
          % (out_path, len(linear_a), len(linear_b), len(table)))


def main():
    import sys
    seed_file = None
    out_path = OUT_PATH
    args = sys.argv[1:]
    i = 0
    while i < len(args):
        if args[i] == "--seed-file":
            seed_file = args[i + 1]; i += 2
        elif args[i] == "--out":
            out_path = args[i + 1]; i += 2
        else:
            i += 1

    if seed_file:
        blob = fileSeed(seed_file)
    else:
        blob = idaSeed()
    makeTables(blob, out_path)


main()
