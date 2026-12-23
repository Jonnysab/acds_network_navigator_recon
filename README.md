# ACDS Tor browser v16.2

v16.1 = v16 plus the header controls and the floating assistant below. Nothing else was touched, except that Ctrl+Shift+V and F9 no longer pop the assistant open (they only control the microphone).

## What is new in v16.2 (interface layer only)

Everything below is presentation. The engine, vault, AI, cookies and security code are unchanged.

- **Options page in the drawer.** The old menu bar is gone. Security profile (Strict / Hardened / Standard plus the JavaScript switch), Session exempt domains (list, add, remove with a "Sure?" confirm, "Add current site"), the country display choice and the Bookmarks / Inspector buttons now live on the **Options** page of the right-hand drawer (toolbar "Options" button).
- **Country flags or text.** Options -> "Country shown beside the address bar and on tabs": Text (CA), Flag, or Flag and text. Applies to the widget beside the address bar and to every tab. The 257 flags are built in (flag-icons 7.9.0, MIT). Direct tabs get their country from Tor's local geoip table (/usr/share/tor/geoip, IPv4 only); if that file is missing they show no flag.
- **Split screen and floating tab panels.** Right-click any tab -> split to the right, split below, or open as a floating panel (also the toolbar "Split" button). A panel has a grab bar (drag it; pulling a docked panel off its place floats it), and buttons Side/Stack, Float/Dock, Hide (tucks into a chip at the bottom-left; click the chip to bring it back) and Tab (puts the page back in its tab). Floating panels resize from the bottom-right corner and come to the front when clicked. Clicking a panel makes it the target of the address bar, back/forward, zoom and the AI. Closing the tab closes its panel.
- **Assistant on a side edge.** The floating assistant has "Left" and "Right" buttons: it slides in as a full-height panel on that edge, with a grab handle on its inner edge to set the width. Hide retracts it into a small "AI" tab on that edge; dragging the title bar frees it again. The edge is remembered.
- **Easier-to-grab drawer.** The drawer pull tab is larger and can be dragged: pull it left to slide the drawer out and keep pulling to widen it.

Not done: tabs themselves are still a normal tab strip (a page only becomes a sliding panel when you split it); there is no animation when a panel docks or floats; panels do not snap to each other.

## What is new in v16.1
1. **Header bar controls** (left of the title): **AI on/off** (coloured dot: grey off, amber loading or no model, green ready, red error), **Hands-free**, **Mic**, **Hold to talk**, **Speak**, **Assistant** (show/hide the chat panel), a **mic signal meter** (8 rising bars, green when loud enough to count as speech, orange mark = threshold) and **Vol** (popover: speaker slider and Mute, uses `pactl set-sink-volume @DEFAULT_SINK@`; greyed out when `pactl` is missing). Every control has a tooltip and an accessible name for screen readers.
2. **Hands-free driving** (button, or Ctrl+Shift+H): starts the AI if needed, turns the microphone and speech on, turns Talk>Type off, and says what you can say. Then just talk: "open a new tab", "go to example.com", "read this page", "go back", "scroll down", "what time is it", "hide the assistant", "stop listening". Turning the mic off any other way also ends hands-free. Without a speech engine built in (whisper) the mic cannot hear you; the status line in the panel says so.
3. **Clocks** (right of the title): RUNNING (time since the browser started), EXIT (only on a Tor tab: the time in the exit node's country, using that country's main time zone), a zone you choose (click it: presets, or type any name such as Europe/Paris; default UTC; saved in `ui.conf` `[clock] zone`) and LOCAL. "What time is it" speaks all of them.
4. **Assistant panel**: the AI page is now a floating panel over the page. Drag its title bar to move it, drag the corner grip to resize, **Hide** to get it out of the way (the AI keeps running), **Dock** to put it back in the drawer, **Window** to pop it into its own window (closing that window returns it to the floating panel, hidden). Ctrl+Shift+A, the header **Assistant** button, the toolbar AI button and the tool/voice command "show the assistant" all show or hide it. Position, size, mode and shown/hidden are remembered (`ui.conf` `[aipanel]`). On first run it starts visible at the bottom right.
5. The AI page is more compact: **Start-up and browser control** options sit in a collapsed section, so the chat, mic row and entry fit without scrolling.

# v16 (below)

v16 = v15 plus the changes below; nothing else was touched. Everything after this section is v15 text and still applies.

## What is new in v16
1. **AI Start / Stop and autostart** (AI page, top). **Stop AI** cancels running work, closes the control socket and unloads the voice/LLM models; **Start AI** loads them again. The toolbar button reads `AI (off)` while stopped. The checkbox **Start the AI when the browser starts** is remembered (`autostart` in `ai.conf`; the old v15 `enabled` key is honoured once). A stopped AI loads no models at startup.
2. **New AI tools**: `new_tab{url?, route?, profile?}` (blank tab when no url; route direct, isolated or tor), `switch_tab{tab: id|next|previous}`, `panel{page}`, `bookmark`, `bookmarks`, `history`, `zoom{level}`, `find{text}`, `security`. **Typed/spoken commands work even without a model**: "new tab", "new tor tab", "open a new tab with example.com", "open github", "go to example.com", "search for ...", "back", "forward", "reload", "close tab", "next tab", "list tabs", "bookmark this page", "show bookmarks", "zoom in", "scroll down", "show the security tab", "is this site safe". Anything else goes to the model. Commands still go through per-site policy and approvals.
3. **Site page -> "My user agents"**: add, update, duplicate, delete (click Delete, then Sure?), import/export a text file, "Add popular set", "From current tab". Saved in `~/.config/acds_browser/user_agents.conf`. They appear in the Browser identity list as "name (mine)". Deleting one switches saved site rules that used it back to the WebKit default.
4. **Cookies page** (Ctrl+Shift+C): the jar of the current tab, filter, "only this site", masked values, a Problems column (expired, long-lived, SameSite=None without Secure, login-like cookie without HttpOnly/Secure, `__Host-`/`__Secure-` rule breaks, third party, known trackers), delete selected, clear site, clear all (both ask Sure?), clear site storage, **Record changes** (SET / CHANGED / REMOVED lines; Direct tabs also append to `~/.local/share/acds_browser/cookies_record.log`, 0600), save snapshot (Netscape cookies.txt, 0600), and an accept policy (always / no third party / never, saved in `cookies.conf`).
5. **Security page** (Ctrl+Shift+E, with a `Security (n)` badge): anomalies per site: bad or odd cookies, date problems (server clock skew, invalid dates), certificates (expired, expiring, changed, TLS failures), scripts that throw or hang, lookups of things that do not exist (missing elements and resources), timers/requests that time out, HTTP errors (401/403/404/429/5xx), mixed content, login/logout loops and password boxes on http, popups, permission requests, fingerprinting-style API use, crashed web processes. Filter by site, category and level; copy or save a report. Direct tabs are also logged to `~/.local/share/acds_browser/security_anomalies.log` (0600); Tor and isolated tabs stay in memory only.
6. **Right drawer** slides in over the page (300 ms), has a pull tab on the right edge, a drag grip on its left edge (drag to resize, remembered in `ui.conf`; click the grip to close) and Esc closes it. Same pages and behaviour as before.
7. **Tor profiles are editable**: each profile has "Edit or delete this profile": name, exit countries, strict, dual stack, SOCKS and control port (external profiles: SOCKS port). Saving checks that ports are free (other profiles and, when stopped, the operating system), and a running profile restarts on the new settings. **Reset ports to defaults** puts back `19050 + 2*id` / `+1`. **Delete profile** (Sure?) closes that profile's open tabs, stops Tor and removes it. New profiles take the lowest free id, so ports freed by a deleted profile are reused. Control ports are now saved with the profile. The Tor data folder of a deleted profile is left on disk.



1. **An AI that can drive the browser** (open a page in a Tor, isolated or direct tab, search, read, click, type, sign in).
2. **A login vault**: site logins in an encrypted file you unlock with a passphrase. Save, autofill, generate, edit.
3. **Voice in the browser**: your voice chat (v4), turned into an embeddable panel inside the Assistant drawer page.

## Using it
| Key | What |
|---|---|
| Ctrl+Shift+A / toolbar **AI** | Assistant page: chat box, mic, approvals, "Browser control" options |
| Ctrl+Shift+L / toolbar **Keys** | Login vault page |
| Ctrl+Shift+V | toggle the microphone |
| hold **F9** | push-to-talk |
| Ctrl+Shift+T / S / K / D | Tor, Site, Certs, Downloads pages (as before) |
| Ctrl+Shift+C / E | Cookies, Security pages (new in v16) |

Say or type things like "open google in a tor tab and search for ...", "read this page", "click the second result", "log me in here".
Every AI step is written to the Audit log. At most 12 tool steps run per message; **Stop** cancels.

### AI tools
`tabs`, `open{url, route: direct|isolated|tor}`, `goto`, `search`, `back`, `forward`, `reload`, `close_tab`, `read{max_chars}`,
`click{ref}`, `type{ref,text,submit}`, `select{ref,value}`, `scroll`, `wait`, `login{submit,account}`.
`read` lists the page text and numbered elements (`[3] button "Go"`); `click`/`type` use those numbers.
Navigation, click, type and login return a short read of the resulting page.

### Per-site policy (Site page)
* **AI access**: Off / Read-only (default) / Interact. Click, type and select on a site that is not "Interact" show an approval bar (Allow once / Always on this site / Deny, 120 s).
* **AI may sign in**: off by default. When off, `login` asks first.
* **Logins**: Ask to save (default) / Auto-fill when unlocked / Never offer.

### Login vault (Keys page)
* First use: choose a passphrase (cannot be recovered if forgotten). File: `~/.local/share/acds_browser/logins.acdsl`, mode 0600, `.bak` kept.
* scrypt (N=2^15) derives the key; AES-256-GCM over a compressed container (same container as the download vault); lockout after repeated wrong passphrases.
* After you submit a login on an https page (http only for localhost) a bar offers **Save / Update / Not now / Never for this site**. If the vault is locked it says "Unlock & save".
* **This page** lists matches: **Fill** or **Fill & sign in**. Auto-fill when policy is "Auto-fill", the vault is unlocked and exactly one login matches.
* Add or edit entries, generate a 20-character password, copy (clipboard cleared after 20 s), delete (click twice). Auto-lock after N idle minutes (default 15), change passphrase under "Vault settings".
* A login is saved for the exact host you were on and released only to that host or a true subdomain of it (edit the site to `example.com` to cover subdomains).

### Voice
Settings live on the panel's Settings page (`~/.config/acds_voice/settings.ini`).
* **External AI command**: any program that reads `{"messages":[...]}` JSON on stdin and prints the reply on stdout (a wrapper for a stronger model, an API, ollama...). `tests/fake_llm.py` is a minimal example.
* Built-in local engines are optional: build with `make WHISPER_CFLAGS=... WHISPER_LIBS=... LLAMA_CFLAGS=... LLAMA_LIBS=...`. Without them the panel runs with a stub speech engine and the external command.
* The model asks the browser to act by writing `<<ACTION {"tool":"open","url":"..."}>>`; these are hidden from the chat bubble and from speech.

### Control socket (off by default)
Assistant page -> Browser control -> "Control socket", or `socket=true` in `~/.config/acds_browser/ai.conf` (`[ai]` group).
`$XDG_RUNTIME_DIR/acds_browser_ai.sock`, mode 0600. JSON lines: `{"id":"1","tool":"open","url":"https://example.com"}` -> `{"id":"1","ok":true,"text":"..."}`.
The same tools, the same per-site policy and approvals. `tests/gui/aicli.py` is a client.

### What the AI never gets
* Passwords: not in `read`, not in tool results, not typeable by the AI (password, hidden and file inputs are refused). `login` fills inside the page after a host check.
* But usernames can show as a field `value=` in `read` output, and page text goes to whatever model you configured.

## Safety model (web pages are untrusted)
Page text is sanitised (`<<` becomes `‹‹`) and capped; actions are parsed only from assistant output, never from tool results;
per-site Off/Read-only/Interact; approvals; the step cap; audit log; login only on host match over https.

## Download vault: what happens to a download
1. **Policy.** `Site settings -> Downloads` per site: *Blocked* (default) / *Sealed vault* / *RAM vault*.
   A blocked download is cancelled and shows up in **Downloads** with an "Allow this site & retry" button.
2. **Staging.** An allowed download never touches `~/Downloads`. It lands in a private 0700 tmpfs dir
   (`$XDG_RUNTIME_DIR/acds-vault-UID/stage`, fallback `/dev/shm`) under a random name. The remote file name is never used as a path.
3. **Static scan (pure C, every file, every type).** magic-byte type vs. the name's type, double extensions, RTL-override names,
   executables hidden in non-executables (ELF/PE/Mach-O carved from any offset), data appended after JPEG/PNG end,
   code markers inside images, PDF `/JavaScript /OpenAction /Launch /EmbeddedFile`, ZIP/Office (zip-slip, macros, executables in archives,
   bombs), OLE macros, HTML/script obfuscation (eval/unescape/atob/iframe/…), base64 blobs, entropy.
4. **Seal.** The file goes into `<id>.avault`: zlib-compressed, **AES-256-GCM** encrypted (tamper = refuses to open). The plaintext staging copy is overwritten and deleted.
   Sealed vault: `~/.local/share/acds_browser/vault/`. RAM vault: tmpfs only, wiped at exit.
5. **Ghidra** (executables, and any executable carved out of another file): `analyzeHeadless` + `scripts/AcdsReport.java`,
   inside **bubblewrap** (no network, read-only system, private /tmp, only the work dir writable, no host $HOME, dies with the browser).
   It reports imports by category, unbounded `strcpy/sprintf/gets/…` call sites, `system/popen`, injection/persistence/anti-debug APIs,
   W+X sections, packed sections, interesting strings and **decompiled C of the functions that call the unsafe functions**.
6. **Verdict** CLEAN / INFO / SUSPICIOUS / DANGEROUS / UNINSPECTED with a one-line headline and the findings, **stored back in the vault next to the file**
   (`report.txt`, `analysis.log`, `ghidra_report.json`). An executable that Ghidra could not analyse is UNINSPECTED, never "clean".

## UI (right drawer -> Downloads, Ctrl+Shift+D, or the status-bar button)
List of downloads with verdict dot -> findings -> buttons (Copy out, Save report, Re-inspect, Cancel, Delete) -> **live Ghidra console** with a command line:
`help status where cancel rerun export <path> report <path> set ghidra <dir> | java <dir> | timeout N | maxmb N | sandbox on|off | ghidra_all on|off | gui yes | clear`.
"Copy out" is blocked for DANGEROUS/UNINSPECTED files until you tick "I understand"; copies are written 0600, never executable, never overwrite.
Delete needs a second click and overwrites the vault file. Settings (Ghidra dir, size cap, timeout, sandbox, key) are in *Vault settings*; saved in `~/.config/acds_browser/vault.conf`.

## Build / run
```
sudo apt install libgtk-3-dev libwebkit2gtk-4.1-dev libjson-glib-dev libssl-dev zlib1g-dev libpulse-dev python3
make                 # builds acds_browser_v16 (-Wall -Wextra clean)
./acds_browser_v16
make check           # engine tests (needs a display for the voice test; uses xvfb-run if DISPLAY is unset)
sh tests/gui/gui_smoke.sh   # GUI smoke test under Xvfb (throwaway HOME)
```
Runtime: bubblewrap, a JDK 17+ and Ghidra only for the Ghidra part; `espeak-ng` (or any TTS command) for speech.

## Honest limits
* v16: the Security page reports what the page and WebKit expose. Cookie problems come from the cookie jar and from scripts that set cookies; WebKit does not appear to hand over raw `Set-Cookie` headers, so cookies the engine rejects outright (for example an already-expired one) may not be listed. It is a diagnostic, not a security guarantee.
* v16: detection of "script timeouts" and "looks for things that do not exist" is heuristic (an unresponsive-page heartbeat, slow/aborted requests, repeated failed lookups); expect some false alarms and misses.
* v16: after a Tor profile's ports change, tabs already open keep the old proxy; close and reopen them (the editor tells you how many).
* The default AI policy is **Read-only on every site, including sites you are logged in to**. Reading happens in your real sessions and the text goes to your model. Set sensitive sites (bank, mail) to **Off**.
* WebKitGTK 4.1 only offers a main-world script handler, so a hostile page could forge a "Save this login?" bar. It still needs your click, and a per-tab nonce makes forging harder, not impossible.
* Forgotten login-vault passphrase = lost logins (by design).
* Logins are stored per exact host. `registrable()` (used for site policies) is naive, not a public-suffix list.
* `login` with several matches picks the first unless `account` is given.
* Reading is text-based: canvas-only or heavily scripted pages, CAPTCHAs and 2FA need you.
* Voice quality depends on your whisper/llama builds or external command; none were available where this was built.

## v16.3

- Library bookmarks list is about 2.7x taller. A date (weekday, day month year) sits left of the local time. Options drawer: themed focus ring instead of the black dotted one; a "Wide" button and the pull tab let it use nearly the whole window (max 1700 px).
- Every tab shows a light-bulb AI icon after the DIR/ISO/TOR badge: dim = off, whitish = read only, yellow = read and interact. Right-click the tab: three check items switch this tab at once (clicking the checked one undoes it), "Save as the default for <site>" writes the site rule (also editable in Options > Site). The override ends when the tab moves to another site.
- Two tiny chips on each tab (yellow medium, red high) show distinct events for that tab's site and blink for 8 s after a new one. Tab menu: "Show this site's security details in Options".
- The header title area is now a security HUD (PAGES / FILES / COOKIES): green, amber or red edge, medium / high counts. Hover or click a cell for counts, last events, "Open details in Options" and "Ask AI". Each medium or high event pops a balloon for 2 s (longer while the pointer is on it) with a "why it matters" line, Ask AI, Details, Close.
- Downloads flagged suspicious, dangerous or uninspectable by the vault become "File downloads" events (kept in memory only).
- Ask AI (balloon, HUD, Options > Security) starts the assistant if needed and sends the event as labelled untrusted data. The assistant's `security` tool accepts scope all, min_sev, category, limit.

## v16 update: model-agnostic chat, think mode, logo and About window
- Voice settings: new "Thinking mode" (Off / Model default / On). The chat template is read from the GGUF
  (llama_model_chat_template); reasoning blocks (<think>, <thinking>, <reasoning>, gpt-oss channels) are never shown or spoken.
- Header: the compass logo is the window icon and left icon, plus a clickable logo button after the Security Alerts
  that opens the About window (ship's manifest). Edit names, ranks, heading and logo under Options > Ship's manifest.
- Manifest data: ~/.config/acds_browser/manifest.conf. Logo source PNGs: assets/ (regenerate acds_logo.h with make).
