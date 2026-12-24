"""Generate a local management PIN without overwriting an existing one."""
from pathlib import Path
import os
import secrets

path = Path(__file__).resolve().parent / "main" / "editor_pin.h"
try:
    fd = os.open(path, os.O_CREAT | os.O_WRONLY | os.O_EXCL, 0o600)
except FileExistsError:
    print("Keeping existing local PIN.")
else:
    with os.fdopen(fd, "w") as config:
        print('#define EDIT_PIN "' + str(100000 + secrets.randbelow(900000)) + '"', file=config)
    print("Generated main/editor_pin.h. View the PIN on the device.")
