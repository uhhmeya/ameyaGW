import random, socket, struct, subprocess, tempfile, time
from concurrent.futures import ThreadPoolExecutor
from functools import partial
from multiprocessing import Process
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path


GW_PATH = Path(__file__).resolve().parent / "cmake-build-debug" / "ameyaGW"

def serve(port, folder):
    SimpleHTTPRequestHandler.protocol_version = "HTTP/1.1"
    SimpleHTTPRequestHandler.disable_nagle_algorithm = True
    SimpleHTTPRequestHandler.log_message = lambda *args: None
    handler = partial(SimpleHTTPRequestHandler, directory=folder)
    ThreadingHTTPServer(("127.0.0.1", port), handler).serve_forever()

def recv(s, n):
    data = b""
    while len(data) < n:
        chunk = s.recv(n - len(data))
        if not chunk:
            raise ConnectionError("gateway closed the connection")
        data += chunk
    return data

def cl(stop):
    with socket.create_connection(("127.0.0.1", 8080), timeout=5) as s:
        while time.time() < stop:
            p = random.choice(["/a", "/b", "/c"])
            req = f"GET {p} HTTP/1.1\r\n\r\n".encode()

            s.sendall(struct.pack("!I", len(req)) + req)

            (n,) = struct.unpack("!I", recv(s, 4))
            recv(s, n)

def main():

    cmake = "/Applications/CLion.app/Contents/bin/cmake/mac/aarch64/bin/cmake"
    subprocess.run([cmake, "--build", str(GW_PATH.parent)], check=True)

    fa = tempfile.mkdtemp()
    fb = tempfile.mkdtemp()
    fc = tempfile.mkdtemp()

    Path(fa, "a").write_text("hi A")
    Path(fb, "b").write_text("hi B")
    Path(fc, "c").write_text("hi C")

    for p,f in [(9001, fa), (9002, fb), (9003, fc)]:
        Process(target=serve, args=(p, f), daemon=True).start()

    time.sleep(1)

    gw = subprocess.Popen([str(GW_PATH)])

    time.sleep(1)

    stop = time.time() + 2
    with ThreadPoolExecutor(max_workers=20) as pool:
        for _ in range(20):
            pool.submit(cl, stop)

    gw.terminate()


if __name__ == "__main__":
    main()
