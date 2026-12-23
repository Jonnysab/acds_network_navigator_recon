import socket, json, sys
class C:
    def __init__(self, path):
        self.s = socket.socket(socket.AF_UNIX); self.s.settimeout(150); self.s.connect(path); self.f = self.s.makefile("rw"); self.n = 0
    def call(self, **kw):
        self.n += 1; kw["id"] = str(self.n); self.f.write(json.dumps(kw) + "\n"); self.f.flush()
        r = json.loads(self.f.readline()); assert r["id"] == str(self.n); return r
