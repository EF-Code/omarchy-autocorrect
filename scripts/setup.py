"""Install the offline Fcitx module in this account and enable ordinary typing."""

import fcntl
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
IM = "omarchy-autocorrect"
DATA = Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local/share")
FCITX = Path(os.environ.get("FCITX_DATA_HOME") or DATA / "fcitx5")
ADDON = FCITX / "addon" / (IM + ".conf")
METHOD = FCITX / "inputmethod" / (IM + ".conf")
BASE = Path.home() / ".local/lib" / IM
STATE = BASE / "installation.json"
GLOBAL = "fcitx://config/global"
DEFAULTS = {"ActiveByDefault": "True", "ShareInputState": "All"}


def run(*args):
    return subprocess.check_output(args, text=True).strip()


def controller(method, *args):
    reply = run(
        "busctl",
        "--user",
        "--timeout=5s",
        "--json=short",
        "call",
        "org.fcitx.Fcitx5",
        "/controller",
        "org.fcitx.Fcitx.Controller1",
        method,
        *args,
    )
    return json.loads(reply)["data"] if reply else []


def behavior():
    values = controller("GetConfig", "s", GLOBAL)[0]["data"]["Behavior"]["data"]
    return {k: values[k]["data"] for k in DEFAULTS}


def configure(values):
    if not values:
        return
    # Fcitx merges this partial map into its live configuration.
    args = [str(len(values))]
    for key, value in values.items():
        args.extend([key, "s", value])
    controller("SetConfig", "sv", GLOBAL, "a{sv}", "1", "Behavior", "a{sv}", *args)
    current = behavior()
    if any(current[k] != v for k, v in values.items()):
        raise RuntimeError("Fcitx rejected the activation settings")


def group_info(group):
    layout, items = controller("InputMethodGroupInfo", "s", group)
    return layout, items


def set_group(group, layout, items):
    args = [group, layout, str(len(items))]
    for name, override in items:
        args.extend([name, override])
    controller("SetInputMethodGroupInfo", "ssa(ss)", *args)
    controller("Save")
    if group_info(group) != (layout, items):
        raise RuntimeError("Fcitx did not retain the input method group")


def write(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as tmp:
        tmp.write(content)
    os.replace(tmp.name, path)


def persist(state):
    data = json.dumps(state).encode()
    if not STATE.exists() or STATE.read_bytes() != data:
        write(STATE, data)


def release_id():
    digest = hashlib.sha256()
    for directory in ("src", "fcitx", "third_party/makes-sense", "model"):
        for path in sorted((ROOT / directory).iterdir()):
            if path.is_file() and not path.name.startswith("candidate-scores"):
                digest.update(path.read_bytes())
    digest.update((ROOT / "CMakeLists.txt").read_bytes())
    digest.update(run("fcitx5", "--version").encode())
    return digest.hexdigest()[:20]


def build(dest):
    if (dest / (IM + ".so")).is_file():
        return
    for tool in ("cmake", "make", "cc", "c++"):
        if not shutil.which(tool):
            raise RuntimeError(
                f"Missing {tool}. Install base-devel, cmake, openssl and fcitx5."
            )
    with tempfile.TemporaryDirectory(dir=BASE) as tmp:
        out = Path(tmp)
        subprocess.run(
            [
                "cmake",
                "-S",
                ROOT,
                "-B",
                out,
                "-DCMAKE_BUILD_TYPE=Release",
                "-DAUTOCORRECT_DATA_DIR=" + str(dest),
            ],
            check=True,
        )
        subprocess.run(
            ["cmake", "--build", out, "-j2", "--target", IM, "candidate_scores"],
            check=True,
        )
        stage = out / "release"
        stage.mkdir()
        for name in ("student.bin", "words.txt", "known-english.txt"):
            shutil.copyfile(ROOT / "model" / name, stage / name)
        for name in ("candidate-scores.bin", IM + ".so"):
            shutil.copyfile(out / name, stage / name)
        stage.rename(dest)


def restart():
    controller("Save")
    if not controller("CanRestart")[0]:
        raise RuntimeError("Restart Fcitx to finish installing the updated module")
    # Some session managers replace the bus owner before Restart can reply.
    bus = [
        "busctl",
        "--user",
        "call",
        "org.freedesktop.DBus",
        "/org/freedesktop/DBus",
        "org.freedesktop.DBus",
        "GetNameOwner",
        "s",
        "org.fcitx.Fcitx5",
    ]
    old = run(*bus)
    try:
        controller("Restart")
    except subprocess.CalledProcessError:
        pass
    for _ in range(60):
        time.sleep(0.2)
        try:
            if run(*bus) != old:
                controller("CurrentInputMethodGroup")
                return
        except subprocess.CalledProcessError:
            pass
    raise RuntimeError("Fcitx did not return after restart")


def install(state):
    group = controller("CurrentInputMethodGroup")[0]
    dest = BASE / release_id()
    build(dest)
    # Keep removal available when the shell has already deleted the checkout.
    cleanup = BASE / "setup.py"
    if not cleanup.exists() or cleanup.read_bytes() != Path(__file__).read_bytes():
        write(cleanup, Path(__file__).read_bytes())
    addon = (ROOT / "fcitx" / (IM + "-addon.conf")).read_text()
    addon = addon.replace("Library=" + IM, "Library=" + str(dest / IM))
    method = (ROOT / "fcitx" / (IM + ".conf")).read_text()
    if not state:
        state = {
            "group": group,
            "added": False,
            "settings": {},
            "addon": ADDON.read_text() if ADDON.exists() else None,
            "method": METHOD.read_text() if METHOD.exists() else None,
        }
    changed = state.get("pending", False)
    for path, content in ((METHOD, method), (ADDON, addon)):
        if not path.exists() or path.read_text() != content:
            state["pending"] = True
            persist(state)
            write(path, content.encode())
            changed = True
    if changed:
        restart()
        state.pop("pending", None)
    group = state["group"]
    if group not in controller("InputMethodGroups")[0]:
        raise RuntimeError(
            "The configured group was removed. Select Autocorrect in Fcitx settings."
        )
    layout, items = group_info(group)
    if not items:
        raise RuntimeError("Fcitx needs a keyboard layout before adding Autocorrect")
    if not any(name == IM for name, _ in items):
        state["added"] = True
        persist(state)
        items.append([IM, ""])
        set_group(group, layout, items)
    # A multilingual profile may have a deliberately chosen default IM.
    # Do not make another engine start everywhere or couple unrelated layouts.
    simple = (
        len(items) == 2 and items[0][0].startswith("keyboard-") and items[1][0] == IM
    )
    if "configured" not in state and (
        not simple or len(controller("InputMethodGroups")[0]) != 1
    ):
        state["configured"] = False
        print(
            "Select Autocorrect from the bar to use it with this multi-method profile."
        )
    if "configured" not in state:
        before = behavior()
        if not state["settings"]:
            state["settings"] = {k: v for k, v in before.items() if v != DEFAULTS[k]}
        persist(state)
        configure({k: DEFAULTS[k] for k in state["settings"]})
        state["configured"] = True
        if controller("CurrentInputMethodGroup")[0] == group:
            controller("SetCurrentIM", "s", IM)
    persist(state)


def remove(state):
    if not state:
        return
    current = behavior()
    configure({k: v for k, v in state["settings"].items() if current[k] == DEFAULTS[k]})
    if state["added"] and state["group"] in controller("InputMethodGroups")[0]:
        layout, items = group_info(state["group"])
        remaining = [item for item in items if item[0] != IM]
        if remaining and items != remaining:
            set_group(state["group"], layout, remaining)
    for path, key in ((ADDON, "addon"), (METHOD, "method")):
        if state[key] is None:
            path.unlink(missing_ok=True)
        else:
            write(path, state[key].encode())
    restart()
    STATE.unlink()
    (BASE / "setup.py").unlink(missing_ok=True)


def main():
    BASE.mkdir(mode=0o700, parents=True, exist_ok=True)
    with (BASE / "setup.lock").open("w") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        state = json.loads(STATE.read_text()) if STATE.exists() else {}
        if sys.argv[1:] == ["remove"] and not state:
            return
        if not shutil.which("fcitx5"):
            raise RuntimeError(
                "Install fcitx5 and the Fcitx frontend for your toolkit."
            )
        # The shell and Fcitx start concurrently during login.
        for attempt in range(20):
            try:
                controller("CurrentInputMethodGroup")
                break
            except subprocess.CalledProcessError:
                if attempt == 19:
                    raise
                time.sleep(0.4)
        if sys.argv[1:] == ["remove"]:
            remove(state)
        elif sys.argv[1:] in ([], ["install"]):
            install(state)
        else:
            raise SystemExit("Usage: setup.py [install|remove]")


if __name__ == "__main__":
    try:
        main()
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        sys.exit(f"Autocorrect setup failed: {error}")
