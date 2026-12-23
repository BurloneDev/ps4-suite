"""Une los XML de patches/xml (patch1.zip) en assets/patches.bin, sin repetidos.

Uso: python3 tools/make_bundle.py carpeta/patches/xml assets/patches.bin
Los documentos quedan separados por un byte nulo.
"""
import pathlib
import re
import sys

docs, first = [], {}
for path in sorted(pathlib.Path(sys.argv[1]).glob("*.xml")):
    text = re.sub(rb"<!-- File generated.*?-->\s*", b"", path.read_bytes())
    if text not in docs:
        docs.append(text)
    first[path.stem] = docs.index(text)
# La app busca el primer documento que nombra el ID: debe ser el de su archivo.
for title_id, index in first.items():
    tag = re.compile(rb"<ID>\s*" + title_id.encode() + rb"\s*</ID>")
    found = next((i for i, d in enumerate(docs) if tag.search(d)), None)
    if found != index:
        sys.exit(f"{title_id}: documento ambiguo")
pathlib.Path(sys.argv[2]).write_bytes(b"\0".join(docs))
print(f"{len(first)} juegos, {len(docs)} documentos")
