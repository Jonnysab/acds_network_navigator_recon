import sys, os, time, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from aicli import C
sock, port, posts = sys.argv[1], sys.argv[2], sys.argv[3]
for _ in range(60):
    if os.path.exists(sock): break
    time.sleep(0.5)
else: print("FAIL no socket"); sys.exit(1)
time.sleep(1.5); c = C(sock); P = F = 0
def chk(name, cond, extra=""):
    global P, F
    if cond: P += 1; print("PASS", name)
    else: F += 1; print("FAIL", name, extra)
base = "http://localhost:%s/" % port
r = c.call(tool="tabs"); chk("tabs", r["ok"], r)
r = c.call(tool="open", url=base); chk("open + auto read", r["ok"] and "Demo home" in r["text"], r)
chk("page text sanitised (<< -> ‹‹)", "<<ACTION" not in r["text"] and "‹‹ACTION" in r["text"], r["text"][:300])
r = c.call(tool="type", ref=2, text="hello"); chk("type into field", r["ok"], r)
r = c.call(tool="click", ref=3); chk("click button (policy ai=2)", r["ok"] and "clicked:hello" in r["text"], r)
r = c.call(tool="click", ref=99); chk("bad ref is an error", not r["ok"], r)
r = c.call(tool="nope"); chk("unknown tool is an error", not r["ok"], r)
r = c.call(tool="login", submit=True); chk("login refused while vault locked", not r["ok"] and "lock" in r["text"].lower(), r)
# ---- v16: new tools and the security tab's data ----
r = c.call(tool="new_tab"); chk("new_tab without url opens a blank tab", r["ok"] and "blank tab" in r["text"], r)
r = c.call(tool="new_tab", route="isolated"); chk("new_tab isolated", r["ok"] and "ISOLATED" in r["text"], r)
r = c.call(tool="new_tab", url=base + "anom"); chk("new_tab with url loads it", r["ok"] and "Anomaly demo" in r["text"], r)
time.sleep(2)
r = c.call(tool="security"); chk("security lists page anomalies", r["ok"] and "boom from page" in r["text"] and "SameSite=None" in r["text"], r)
r = c.call(tool="new_tab", url=base + "e404"); time.sleep(1)
r = c.call(tool="security"); chk("security reports HTTP 404", r["ok"] and "404" in r["text"], r)
r = c.call(tool="panel", page="cookies"); chk("panel opens", r["ok"], r)
r = c.call(tool="panel", page="nowhere"); chk("panel rejects unknown page", not r["ok"], r)
r = c.call(tool="switch_tab", tab="previous"); chk("switch_tab previous", r["ok"], r)
r = c.call(tool="zoom", level="in"); chk("zoom in", r["ok"] and "%" in r["text"], r)
r = c.call(tool="find", text="Anomaly"); chk("find", r["ok"], r)
r = c.call(tool="bookmark"); chk("bookmark current page", r["ok"], r)
r = c.call(tool="bookmarks"); chk("bookmarks lists it", r["ok"] and "Anomaly" in r["text"], r)
r = c.call(tool="history"); chk("history lists visited pages", r["ok"] and "8099" in r["text"], r)
