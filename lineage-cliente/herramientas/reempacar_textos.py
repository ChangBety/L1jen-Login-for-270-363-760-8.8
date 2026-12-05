#!/usr/bin/env python3
"""Repack Text.pak / Text.idx replacing entries with loose plain files.

Usage: reempacar_textos.py <carpeta_juego> [--overlay <carpeta>]

Every entry whose name exists as a plain UTF-8 file in <carpeta>/text (or in
--overlay) is replaced by that file (DES-encrypted again, 8-byte blocks). The
rest of the pak is copied verbatim. Originals are kept as Text.pak.orig /
Text.idx.orig (only written once).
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


def cifrar(datos: bytes) -> bytes:
    cif = DES.new(KEY, DES.MODE_ECB)
    n = len(datos) // 8 * 8
    if n == 0:
        return datos
    return cif.encrypt(datos[:n]) + datos[n:]


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("juego")
    ap.add_argument("--overlay", default=None)
    a = ap.parse_args()

    idx_path = os.path.join(a.juego, "Text.idx")
    pak_path = os.path.join(a.juego, "Text.pak")
    with open(idx_path, "rb") as f:
        idx = f.read()
    with open(pak_path, "rb") as f:
        pak = f.read()

    (n,) = struct.unpack_from("<I", idx, 0)
    tabla = descifrar(idx[4:4 + n * 28])

    entradas = []
    for i in range(n):
        ofs, nom, tam = struct.unpack_from("<I20sI", tabla, i * 28)
        nombre = nom.split(b"\0")[0].decode("latin-1").lower()
        entradas.append([ofs, nom, tam, nombre])

    carpetas = [os.path.join(a.juego, "text")]
    if a.overlay:
        carpetas.append(a.overlay)

    nuevo = bytearray()
    cambios = 0
    # write in original offset order so unrelated data keeps its layout
    for e in sorted(entradas, key=lambda x: x[0]):
        ofs, nom, tam, nombre = e
        crudo = pak[ofs:ofs + tam]
        reemplazo = None
        if nombre:
            for c in carpetas:
                ruta = os.path.join(c, nombre)
                if os.path.isfile(ruta):
                    with open(ruta, "rb") as g:
                        datos = g.read()
                    try:
                        datos.decode("utf-8")
                    except UnicodeDecodeError:
                        break  # leftover binary copy: keep the original entry
                    reemplazo = datos
                    break
        if reemplazo is None:
            contenido = crudo
        else:
            relleno = (-len(reemplazo)) % 8
            contenido = cifrar(reemplazo + b"\0" * relleno)
            cambios += 1
        e.append(len(nuevo))
        e.append(len(contenido))
        nuevo += contenido
        resto = len(nuevo) % 8
        if resto:
            nuevo += b"\0" * (8 - resto)

    # rebuild the index table (same order as the original)
    tabla_out = bytearray()
    for e in entradas:
        ofs, nom, tam, nombre, nuevo_ofs, nuevo_tam = e
        tabla_out += struct.pack("<I20sI", nuevo_ofs, nom, nuevo_tam)

    if not os.path.exists(pak_path + ".orig"):
        with open(pak_path, "rb") as f, open(pak_path + ".orig", "wb") as g:
            g.write(f.read())
    if not os.path.exists(idx_path + ".orig"):
        with open(idx_path, "rb") as f, open(idx_path + ".orig", "wb") as g:
            g.write(f.read())

    with open(pak_path, "wb") as f:
        f.write(nuevo)
    with open(idx_path, "wb") as f:
        f.write(struct.pack("<I", n) + cifrar(bytes(tabla_out)) + idx[4 + n * 28:])

    print(f"{cambios} entradas reemplazadas, pak {len(pak)} -> {len(nuevo)} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())