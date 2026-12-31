"""Exercise the per-user installer on a private bus with a disposable profile."""

import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def session():
    sys.path.insert(0, str(ROOT / "scripts"))
    import setup

    # Require a new private session before exercising the live controller.
    if not os.environ.get("DBUS_SESSION_BUS_ADDRESS") or Path.home() != Path(
        os.environ["TEST_HOME"]
    ):
        raise RuntimeError("Expected an isolated desktop and test home")
    profile = Path.home() / "config/fcitx5/profile"
    profile.parent.mkdir(parents=True)
    profile.write_text("""[Groups/0]
Name=Test
Default Layout=us
DefaultIM=keyboard-us

[Groups/0/Items/0]
Name=keyboard-us

[GroupOrder]
0=Test
""")
    with (Path.home() / "fcitx.log").open("w") as log:
        subprocess.Popen(
            [
                "fcitx5",
                "--disable",
                "all",
                "--enable",
                "keyboard,dbus,dbusfrontend,omarchy-autocorrect",
            ],
            stdout=log,
            stderr=log,
        )
    for _ in range(50):
        if (
            subprocess.call(["fcitx5-remote", "--check"], stdout=subprocess.DEVNULL)
            == 0
        ):
            break
        time.sleep(0.1)
    else:
        raise RuntimeError("Test daemon failed to start")
    before = setup.behavior()
    original = setup.group_info("Test")
    command = [sys.executable, "-I", ROOT / "scripts/setup.py"]
    subprocess.run(command, check=True)
    assert setup.group_info("Test") == ("us", [["keyboard-us", ""], [setup.IM, ""]])
    assert setup.behavior() == setup.DEFAULTS
    assert setup.controller("FullInputMethodGroupInfo", "s", "Test")[1] == setup.IM
    installed = setup.STATE.read_bytes()
    setup.configure({"ActiveByDefault": "False"})
    subprocess.run(command, check=True)
    assert setup.STATE.read_bytes() == installed
    assert setup.behavior()["ActiveByDefault"] == "False"
    subprocess.run(
        [sys.executable, "-I", setup.BASE / "setup.py", "remove"], check=True
    )
    assert setup.group_info("Test") == original
    assert setup.behavior() == before
    assert not setup.STATE.exists()
    # A second keyboard is an existing user choice. Keep both and their order.
    layout, methods = original
    methods.append(["keyboard-gb", ""])
    setup.set_group("Test", layout, methods)
    subprocess.run(command, check=True)
    assert setup.group_info("Test") == (layout, methods + [[setup.IM, ""]])
    assert setup.behavior() == before
    subprocess.run([*command, "remove"], check=True)
    assert setup.group_info("Test") == (layout, methods)
    print(
        "First activation, repeat setup, preferences, extra layouts and removal passed"
    )


def main():
    with tempfile.TemporaryDirectory() as tmp:
        home = Path(tmp)
        runtime = home / "runtime"
        runtime.mkdir(mode=0o700)
        env = {
            "HOME": tmp,
            "TEST_HOME": tmp,
            "PATH": os.environ["PATH"],
            "XDG_RUNTIME_DIR": str(runtime),
            "XDG_CONFIG_HOME": str(home / "config"),
            "XDG_DATA_HOME": str(home / "data"),
            "XDG_CACHE_HOME": str(home / "cache"),
            "LC_ALL": "C.UTF-8",
        }
        try:
            subprocess.run(
                [
                    "dbus-run-session",
                    "--",
                    sys.executable,
                    "-I",
                    "-c",
                    "import runpy; runpy.run_path('tests/first_use.py')['session']()",
                ],
                cwd=ROOT,
                env=env,
                check=True,
                timeout=180,
            )
        except subprocess.CalledProcessError:
            if (home / "fcitx.log").exists():
                print((home / "fcitx.log").read_text()[-1000:], file=sys.stderr)
            raise


if __name__ == "__main__":
    main()
