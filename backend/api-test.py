import urllib.request
import urllib.error
import json
import sys
import subprocess
import re
from pathlib import Path

http = urllib.request.build_opener(urllib.request.ProxyHandler({}))

# very simple cli for testing the api

def request(port, feature, data=None):
    method = "GET"
    content = "application/json"

    if feature == "execute":
        method = "POST"
        content = "text/plain"
    elif feature == "import":
        method = "POST"
    elif data is not None:
        method = "PATCH"

    if isinstance(data, str):
        data = data.encode()
    elif data is not None:
        data = json.dumps(data).encode()

    req = urllib.request.Request(
        f"http://127.0.0.1:{port}/{feature}",
        data=data,
        method=method,
        headers={"Content-Type": content},
    )
    with http.open(req, timeout=5) as response:
        return json.load(response)


def choose():
    result = subprocess.run(
        ["lsof", "-nP", "-a", "-c", "backend", "-iTCP", "-sTCP:LISTEN", "-Fn"], # yes ik this is horrible
        capture_output=True,
        text=True,
    )

    ports = sorted({
        int(line.rsplit(":", 1)[1])
        for line in result.stdout.splitlines()
        if line.startswith("n127.0.0.1:")
    })

    if not ports:
        raise ValueError("no instances")

    for i, port in enumerate(ports, 1):
        print(f"{i}) {port}")

    while True:
        choice = input("instance: ")
        if choice.isdecimal() and 1 <= int(choice) <= len(ports):
            return ports[int(choice) - 1]
        print("bad instance")


def run(port, line):
    parts = line.split(maxsplit=2)
    if len(parts) < 2:
        raise ValueError("bad command")

    action, feature = parts[:2]
    if action == "execute":
        path = line.split(maxsplit=1)[1]
        return request(port, "execute", Path(path).expanduser().read_text())

    if action == "import":
        path = Path(line.split(maxsplit=1)[1]).expanduser()
        return request(port, "import", path.read_text())

    if action == "export":
        path = Path(line.split(maxsplit=1)[1]).expanduser()
        path.write_text(json.dumps(request(port, "export"), indent=4) + "\n")
        return {"exported": str(path)}

    if action == "get" and len(parts) == 2:
        return request(port, feature)

    if action == "reset" and len(parts) == 2:
        defaults = request(port, feature)["defaults"]
        return request(port, feature, defaults)

    if action == "batch" and len(parts) == 3:
        return request(port, feature, json.loads(parts[2]))

    if action == "set" and len(parts) == 3:
        field, value = "enabled", parts[2]

        setting = value.split(maxsplit=1)
        if len(setting) == 2:
            field, value = setting

        try:
            value = json.loads(value)
        except json.JSONDecodeError:
            pass

        return request(port, feature, {field: value})

    raise ValueError("bad command")


def main():
    port = choose()

    while True:
        line = input(f"{port}> ").strip()
        if line in ("exit", "quit"):
            return

        try:
            if line == "instances":
                port = choose()
            elif line:
                print(json.dumps(run(port, line), indent=2))
        except urllib.error.HTTPError as error:
            print(error.read().decode(), file=sys.stderr)
        except (ValueError, OSError) as error:
            print(error, file=sys.stderr)

try:
    main()
except (EOFError, KeyboardInterrupt):
    print()
except (ValueError, OSError) as error:
    print(error, file=sys.stderr)
    sys.exit(1)
