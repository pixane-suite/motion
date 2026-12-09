"""Écrit un PSD d'essai (8 bits RVB) : fond bleu (brut), carré rouge à moitié opaque (RLE), texte vert caché dans un
groupe fermé et caché, et un calque nommé en Unicode. Image aplatie = fond + carré."""
import struct
import sys

W, H = 200, 100


def be(fmt, *a):
    return struct.pack(">" + fmt, *a)


def packbits(row):
    out = bytearray()
    i = 0
    n = len(row)
    while i < n:
        j = i
        while j + 1 < n and row[j + 1] == row[i] and j - i < 127:
            j += 1
        if j > i:                                    # répétition
            out += bytes([257 - (j - i + 1) & 255 if False else (256 - (j - i)) & 255, row[i]])
            i = j + 1
        else:                                        # littéral
            k = i
            while k < n and k - i < 128 and not (k + 1 < n and row[k + 1] == row[k]):
                k += 1
            if k == i:
                k = i + 1
            out += bytes([k - i - 1]) + bytes(row[i:k])
            i = k
    return bytes(out)


def canal(plan, w, h, rle):
    if not rle:
        return be("H", 0) + bytes(plan)
    lignes = [packbits(plan[y * w:(y + 1) * w]) for y in range(h)]
    return be("H", 1) + b"".join(be("H", len(l)) for l in lignes) + b"".join(lignes)


def pascal(nom, pad=4):
    b = nom.encode("latin-1", "replace")[:255]
    d = bytes([len(b)]) + b
    while len(d) % pad:
        d += b"\0"
    return d


def calque(nom, rect, plans, opacite=255, cache=False, rle=False, section=None, luni=None, fusion=b"norm"):
    top, left, bottom, right = rect
    w, h = right - left, bottom - top
    donnees = [(cid, canal(p, w, h, rle)) for cid, p in plans]
    rec = be("iiii", top, left, bottom, right) + be("H", len(donnees))
    for cid, d in donnees:
        rec += be("hI", cid, len(d))
    rec += b"8BIM" + fusion + bytes([opacite, 0, 0x02 if cache else 0x00, 0])
    extra = be("I", 0) + be("I", 0) + pascal(nom)
    if luni:
        u = luni.encode("utf-16-be")
        corps = be("I", len(luni)) + u
        if len(corps) % 2:
            corps += b"\0"
        extra += b"8BIM" + b"luni" + be("I", len(corps)) + corps
    if section is not None:
        extra += b"8BIM" + b"lsct" + be("I", 4) + be("I", section)
    rec += be("I", len(extra)) + extra
    return rec, b"".join(d for _, d in donnees)


def plein(w, h, v):
    return bytes([v]) * (w * h)


# du bas vers le haut
couches = []
couches.append(calque("Fond", (0, 0, H, W), [(-1, plein(W, H, 255)), (0, plein(W, H, 20)), (1, plein(W, H, 40)), (2, plein(W, H, 200))]))
couches.append(calque("x", (0, 0, 0, 0), [], section=3))                       # fin de groupe (bas)
couches.append(calque("Texte vert", (10, 10, 30, 60), [(-1, plein(50, 20, 255)), (0, plein(50, 20, 0)), (1, plein(50, 20, 255)), (2, plein(50, 20, 0))]))
couches.append(calque("Groupe caché", (0, 0, 0, 0), [], cache=True, section=2))  # dossier (haut)
couches.append(calque("Carre", (40, 120, 80, 160), [(-1, plein(40, 40, 255)), (0, plein(40, 40, 250)), (1, plein(40, 40, 10)), (2, plein(40, 40, 10))],
                      opacite=128, rle=True, luni="Carré été", fusion=b"scrn"))

info = be("h", len(couches)) + b"".join(r for r, _ in couches) + b"".join(d for _, d in couches)
if len(info) % 2:
    info += b"\0"
info = be("I", len(info)) + info
lmi = info + be("I", 0)                                  # pas de masque global
fichier = b"8BPS" + be("H", 1) + b"\0" * 6 + be("H", 3) + be("I", H) + be("I", W) + be("H", 8) + be("H", 3)
fichier += be("I", 0) + be("I", 0) + be("I", len(lmi)) + lmi
# image aplatie (brute) : fond bleu, carré mélangé en mode « écran » à moitié
R, G, B = bytearray(plein(W, H, 20)), bytearray(plein(W, H, 40)), bytearray(plein(W, H, 200))
for y in range(40, 80):
    for x in range(120, 160):
        i = y * W + x
        for plan, v in ((R, 250), (G, 10), (B, 10)):
            ecran = 255 - (255 - plan[i]) * (255 - v) // 255
            plan[i] = (plan[i] * 127 + ecran * 128) // 255
fichier += be("H", 0) + bytes(R) + bytes(G) + bytes(B)
open(sys.argv[1], "wb").write(fichier)
print("ok", len(fichier))
