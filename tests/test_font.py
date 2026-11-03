"""Compile the production font path with host platform/FreeType test doubles."""
from pathlib import Path
import os
import shlex
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    compiler = shlex.split(os.environ["CC"]) if "CC" in os.environ else [
        next((p for name in ("cc","clang","gcc") if (p := shutil.which(name))), "cc")]
    gfx = (ROOT / "source" / "gfx.c").read_text(encoding="utf-8")
    font_code = gfx[gfx.index("static FT_Library g_ft;"):]
    template = (ROOT / "tests" / "test_font.c").read_text(encoding="utf-8")
    with tempfile.TemporaryDirectory(prefix="ff4-font-checks-",ignore_cleanup_errors=True) as temp:
        directory = Path(temp)
        generated = directory / "test_font.c"
        generated.write_text(template.replace("/* PRODUCTION_FONT_CODE */",font_code),encoding="utf-8")
        executable = directory / ("test_font.exe" if os.name == "nt" else "test_font")
        subprocess.run(compiler + ["-std=gnu11","-O2","-Wall","-Wextra","-Werror",
                       "-I" + str(ROOT / "source"),str(generated),"-o",str(executable)],check=True)
        for scenario in ("selection","switch","service-failure","replacement-failure",
                         "init-failure","face-failure"):
            subprocess.run([str(executable),scenario],check=True)


if __name__ == "__main__":
    main()
