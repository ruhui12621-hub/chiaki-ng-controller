"""Guard the one-way dependency from presentation to session management."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1] / "gui"
seen = set()


def check_layer(path):
    if path in seen:
        return
    seen.add(path)
    text = path.read_text(encoding="utf-8")
    for header in re.findall(r'^\s*#\s*include\s*[<"]([^">]+)', text, re.M):
        if re.search(r"qml|qquick|qjsvalue|qwidget|qwindow|controllertray", header, re.I):
            raise AssertionError(f"{path.name} depends on UI header {header}")
        target = root / "include" / header
        if target.is_file():
            check_layer(target)


check_layer(root / "include/sessionmanager.h")
check_layer(root / "src/sessionmanager.cpp")
sources = list((root / "src").glob("*.cpp")) + list((root / "include").glob("*.h"))
for component, owner in [("StreamSession", "sessionmanager.cpp"),
                         ("QmlBackend", "qmlmainwindow.cpp"),
                         ("QmlSettings", "qmlbackend.cpp"),
                         ("QmlController", "qmlbackend.cpp")]:
    creators = {p.name for p in sources
                if re.search(r"\bnew\s+" + component + r"\s*\(", p.read_text(encoding="utf-8"))}
    if creators != {owner}:
        raise AssertionError(f"Unexpected {component} creators: {creators}")

print(f"Session dependency and ownership checks passed ({len(seen)} files)")
