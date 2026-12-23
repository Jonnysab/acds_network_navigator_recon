#!/usr/bin/env python3
# Test double for the external AI command: reads {"messages":[...]} and answers by simple rules.
import sys, json, os
d = json.load(sys.stdin)
log = os.environ.get("FAKE_LLM_LOG")
if log:
    with open(log, "a") as f: f.write(json.dumps(d) + "\n")
msgs = d["messages"]
last = msgs[-1]
sys.stdout.reconfigure(encoding="utf-8")
def out(s):
    for ch in s:            # slow, char by char, so the UTF-8 / streaming paths are exercised
        sys.stdout.write(ch); sys.stdout.flush()
if last["role"] == "user" and last["content"].startswith("TOOL RESULT"):
    out("Done - the page said: " + last["content"][12:60].replace("\n", " ") + " ✓ café")
elif "demo" in last["content"]:
    out('Sure, opening the demo site. <<ACTION {"tool":"open","url":"http://localhost:8099/"}>>')
elif "open" in last["content"]:
    out('Opening it now. <<ACTION {"tool":"open","url":"https://example.com/?q=a>>b"}>> ')
else:
    out("Hello — plain reply with no action.")
