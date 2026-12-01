"""optech2: run test game windows out of sight.

Checks that need a real window (an OpenGL or Vulkan screen) used to open one on
the desktop, taking the focus from whoever was working there. With gamescope
installed they now run inside a headless gamescope session: the same GPU
rendering, nothing on screen. OPTECH2_SHOW_WINDOWS=1 shows them again (to
watch a check), and without gamescope they open as before.
"""

import os
import shutil


def hidden(command, width, height):
    """The command, wrapped to run in a hidden display of width x height."""
    if os.environ.get("OPTECH2_SHOW_WINDOWS") == "1" or not shutil.which("gamescope"):
        return list(command)
    size = ["-W", str(width), "-H", str(height), "-w", str(width), "-h", str(height)]
    return ["gamescope", "--backend", "headless", *size, "--", *command]
