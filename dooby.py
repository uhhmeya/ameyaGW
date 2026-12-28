import random, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor
from http.client import HTTPConnection
from pathlib import Path

GW_PATH = Path(__file__).resolve().parent / "cmake-build-debug" / "ameyaGW"


def cl(stop):
    while time.time() < stop:
        p = random.choice(["/a", "/b", "/c"])
        c = HTTPConnection("127.0.0.1", 8080, timeout=5)
        c.request("GET", p)
        c.getresponse().read()
        c.close()


def main():
    fa = tempfile.mkdtemp()
    fb = tempfile.mkdtemp()
    fc = tempfile.mkdtemp()

    Path(fa, "a").write_text("hi A")
    Path(fb, "b").write_text("hi B")
    Path(fc, "c").write_text("hi C")

    x = [sys.executable, "-m", "http.server"]
    y = subprocess.DEVNULL

    a = subprocess.Popen(x + ["9001", "-d", fa], stderr=y)
    b = subprocess.Popen(x + ["9002", "-d", fb], stderr=y)
    c = subprocess.Popen(x + ["9003", "-d", fc], stderr=y)

    gw = subprocess.Popen([str(GW_PATH)])

    time.sleep(1)

    stop = time.time() + 2
    with ThreadPoolExecutor(max_workers=20) as pool:
        for _ in range(20):
            pool.submit(cl, stop)

    for p in [gw, a, b, c]: p.terminate()


if __name__ == "__main__":
    main()
