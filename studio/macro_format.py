"""Shared, bounded Automator 2 macro format."""
from dataclasses import dataclass
from pathlib import Path

MAX_EVENTS = 100_000
MAX_DELAY = 3_600_000_000
MAX_DURATION = 86_400_000_000

@dataclass(frozen=True)
class Event:
    us: int
    kind: str
    a: int
    b: int = 0

    def validate(self):
        if not all(type(x) is int for x in (self.us, self.a, self.b)):
            raise ValueError("Event values must be integers")
        if not 0 <= self.us <= MAX_DELAY:
            raise ValueError("Delay must be between zero and one hour")
        if self.kind == "M":
            ok = -100000 <= self.a <= 100000 and -100000 <= self.b <= 100000
        elif self.kind in ("D", "U"):
            ok = self.a in (1, 2, 3) and self.b == 0
        elif self.kind in ("K", "R"):
            ok = 1 <= self.a <= 254 and self.a not in (119, 120, 121) and self.b in (0, 1)
        elif self.kind == "W":
            ok = -12000 <= self.a <= 12000 and self.b == 0
        else:
            ok = False
        if not ok:
            raise ValueError("Invalid action arguments")

def validate(events):
    if len(events) > MAX_EVENTS:
        raise ValueError("Too many events")
    total = 0
    for event in events:
        event.validate()
        total += event.us
    if total > MAX_DURATION:
        raise ValueError("Macro exceeds 24 hours")

def load(path):
    path = Path(path)
    if path.stat().st_size > 16 * 1024 * 1024:
        raise ValueError("File exceeds 16 MB")
    with path.open(encoding="ascii") as f:
        if f.readline().rstrip("\r\n") != "AUTOMATOR 2":
            raise ValueError("Unsupported macro file")
        events = []
        for line in f:
            if len(line.rstrip("\r\n")) > 128:
                raise ValueError("Event row exceeds limit")
            if not line.strip():
                continue
            if len(events) >= MAX_EVENTS:
                raise ValueError("Too many events")
            us, kind, a, b = line.split()
            events.append(Event(int(us), kind, int(a), int(b)))
    validate(events)
    return events

def save(path, events):
    validate(events)
    path = Path(path)
    # Write into the same directory and replace only after a successful write.
    import tempfile, os
    with tempfile.NamedTemporaryFile("w", encoding="ascii", dir=path.parent, delete=False) as f:
        temp = Path(f.name)
        try:
            f.write("AUTOMATOR 2\n")
            for e in events:
                f.write(f"{e.us} {e.kind} {e.a} {e.b}\n")
            f.flush()
        except BaseException:
            f.close()
            temp.unlink(missing_ok=True)
            raise
    try:
        os.replace(temp, path)
    finally:
        temp.unlink(missing_ok=True)
