#!/usr/bin/env python3
"""Dump the entries of an original Lineage Text.pak (DES-encrypted, key in recursos/des.h).

Usage: extraer_textos.py <carpeta_juego> <carpeta_salida> [--html-only]

Text.idx: u32 count, then count * 28 bytes {u32 offset, char[20] name, u32 size},
the whole table DES-encrypted. Text.pak: the files, each one DES-encrypted
(full 8-byte blocks only, the tail stays as it is).
"""
import argparse
import os
import struct
import sys

from Crypto.Cipher import DES

KEY = b"~!@#%^$<"


def descifrar(datos: bytes) -> bytes:
    cif = DES.new(KEY, DES.MODE_ECB)
    n = len(datos) // 8 * 8
    if n == 0:
        return datos
    return cif.decrypt(datos[:n]) + datos[n:]


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("juego")
    ap.add_argument("salida")
    ap.add_argument("--html-only", action="store_true")
    a = ap.parse_args()

    with open(os.path.join(a.juego, "Text.idx"), "rb") as f:
        idx = f.read()
    with open(os.path.join(a.juego, "Text.pak"), "rb") as f:
        pak = f.read()

    (n,) = struct.unpack_from("<I", idx, 0)
    tabla = descifrar(idx[4:4 + n * 28])
    os.makedirs(a.salida, exist_ok=True)
    hechos = 0
    for i in range(n):
        ofs, nom, tam = struct.unpack_from("<I20sI", tabla, i * 28)
        nombre = nom.split(b"\0")[0].decode("latin-1").lower()
        if not nombre or ofs + tam > len(pak):
            continue
        es_html = nombre.endswith(".html") or nombre.endswith(".htm")
        if a.html_only and not es_html:
            continue
        datos = descifrar(pak[ofs:ofs + tam])
        destino = os.path.join(a.salida, nombre)
        os.makedirs(os.path.dirname(destino) or ".", exist_ok=True)
        with open(destino, "wb") as g:
            g.write(datos)
        hechos += 1
    print(f"{hechos} archivos en {a.salida}")
    return 0


if __name__ == "__main__":
    sys.exit(main())