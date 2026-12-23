// ACDS download inspector: runs inside Ghidra's headless analyzer (postScript) and writes a JSON report.
// Usage: -postScript AcdsReport.java <output.json>
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.*;
import ghidra.program.model.symbol.*;
import java.io.*;
import java.util.*;

public class AcdsReport extends GhidraScript {
    static final String[] UNSAFE = { "strcpy", "strcat", "sprintf", "vsprintf", "gets", "scanf", "sscanf", "fscanf", "stpcpy", "wcscpy", "wcscat", "lstrcpy", "lstrcpyA", "lstrcpyW", "lstrcat", "StrCpy", "StrCat", "memcpy", "strncpy", "strncat", "alloca", "mktemp", "tmpnam", "getwd", "realpath", "system", "popen" };
    static final Set<String> UNSAFE_HARD = new HashSet<>(Arrays.asList("strcpy","strcat","sprintf","vsprintf","gets","stpcpy","wcscpy","wcscat","lstrcpy","lstrcpya","lstrcpyw","lstrcat","strcpya","getwd","mktemp","tmpnam"));
    static final Map<String, String[]> CATS = new LinkedHashMap<>();
    static {
        CATS.put("network", new String[]{ "socket","connect","bind","listen","accept","send","recv","sendto","recvfrom","gethostbyname","getaddrinfo","WSAStartup","InternetOpenA","InternetOpenW","InternetOpenUrlA","URLDownloadToFileA","URLDownloadToFileW","HttpSendRequestA","WinHttpOpen","curl_easy_perform","curl_easy_setopt" });
        CATS.put("process", new String[]{ "system","popen","execve","execv","execl","execlp","execvp","fork","vfork","CreateProcessA","CreateProcessW","WinExec","ShellExecuteA","ShellExecuteW","ShellExecuteExW","posix_spawn" });
        CATS.put("injection", new String[]{ "VirtualAlloc","VirtualAllocEx","VirtualProtect","WriteProcessMemory","CreateRemoteThread","NtUnmapViewOfSection","SetWindowsHookExA","SetWindowsHookExW","QueueUserAPC","ptrace","mprotect","process_vm_writev","dlopen","LoadLibraryA","LoadLibraryW","GetProcAddress" });
        CATS.put("persistence", new String[]{ "RegSetValueExA","RegSetValueExW","RegCreateKeyExA","RegCreateKeyExW","CreateServiceA","CreateServiceW","SetFileAttributesA","crontab","chmod","fchmod" });
        CATS.put("anti_analysis", new String[]{ "IsDebuggerPresent","CheckRemoteDebuggerPresent","NtQueryInformationProcess","OutputDebugStringA","ptrace" });
        CATS.put("crypto", new String[]{ "CryptEncrypt","CryptAcquireContextA","CryptAcquireContextW","BCryptEncrypt","EVP_EncryptInit_ex","AES_encrypt","AES_set_encrypt_key" });
        CATS.put("file_destroy", new String[]{ "unlink","remove","DeleteFileA","DeleteFileW","rmdir","shred" });
    }
    static String norm(String n) {
        if (n == null) return "";
        String s = n;
        int at = s.indexOf('@'); if (at > 0) s = s.substring(0, at);
        while (s.startsWith("_") || s.startsWith(".") || s.startsWith("*")) s = s.substring(1);
        if (s.startsWith("imp_")) s = s.substring(4);
        if (s.endsWith("_chk")) s = s.substring(0, s.length() - 4);
        return s;
    }
    static String esc(String s) {
        StringBuilder b = new StringBuilder();
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            switch (c) {
                case '"': b.append("\\\""); break; case '\\': b.append("\\\\"); break; case '\n': b.append("\\n"); break;
                case '\r': b.append("\\r"); break; case '\t': b.append("\\t"); break;
                default: if (c < 0x20 || c > 0x7e) b.append(String.format("\\u%04x", (int) c)); else b.append(c);
            }
        }
        return b.toString();
    }
    static boolean in(String[] a, String s) { for (String x : a) if (x.equalsIgnoreCase(s)) return true; return false; }

    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        String out = args.length > 0 ? args[0] : "acds_ghidra_report.json";
        Program p = currentProgram;
        StringBuilder j = new StringBuilder();
        j.append("{\n \"tool\":\"ghidra\",\n");
        j.append(" \"program\":\"").append(esc(p.getName())).append("\",\n");
        j.append(" \"format\":\"").append(esc(p.getExecutableFormat())).append("\",\n");
        j.append(" \"language\":\"").append(esc(p.getLanguageID().toString())).append("\",\n");
        j.append(" \"compiler\":\"").append(esc(p.getCompilerSpec().getCompilerSpecID().toString())).append("\",\n");
        j.append(" \"image_base\":\"").append(p.getImageBase()).append("\",\n");

        // memory blocks: permissions + entropy
        j.append(" \"blocks\":[");
        boolean firstB = false; int rwx = 0;
        for (MemoryBlock b : p.getMemory().getBlocks()) {
            double ent = -1;
            if (b.isInitialized() && b.getSize() > 0 && b.getSize() <= 16L * 1024 * 1024) {
                try {
                    byte[] data = new byte[(int) b.getSize()]; b.getBytes(b.getStart(), data);
                    long[] cnt = new long[256]; for (byte x : data) cnt[x & 0xff]++;
                    double e = 0; for (long c : cnt) if (c > 0) { double q = (double) c / data.length; e -= q * (Math.log(q) / Math.log(2)); }
                    ent = e;
                } catch (Exception ex) { }
            }
            boolean wx = b.isWrite() && b.isExecute(); if (wx) rwx++;
            if (firstB) j.append(","); firstB = true;
            j.append("\n  {\"name\":\"").append(esc(b.getName())).append("\",\"size\":").append(b.getSize())
             .append(",\"r\":").append(b.isRead()).append(",\"w\":").append(b.isWrite()).append(",\"x\":").append(b.isExecute())
             .append(",\"entropy\":").append(ent < 0 ? "null" : String.format(Locale.ROOT, "%.2f", ent)).append("}");
        }
        j.append("\n ],\n \"rwx_blocks\":").append(rwx).append(",\n");

        // functions + API usage
        FunctionManager fm = p.getFunctionManager();
        int total = 0, ext = 0, thunk = 0;
        Map<String, Set<String>> apiHits = new LinkedHashMap<>();
        Map<String, List<String>> unsafeCalls = new LinkedHashMap<>();   // callee -> "caller@addr"
        Map<String, Function> callersToDecomp = new LinkedHashMap<>();
        List<Function> all = new ArrayList<>();
        for (Function f : fm.getFunctions(true)) { all.add(f); total++; if (f.isThunk()) thunk++; }
        for (Function f : fm.getExternalFunctions()) { all.add(f); ext++; }
        for (Function f : all) {
            String n = norm(f.getName());
            for (Map.Entry<String, String[]> e : CATS.entrySet())
                if (in(e.getValue(), n)) apiHits.computeIfAbsent(e.getKey(), k -> new TreeSet<>()).add(n);
            boolean unsafe = in(UNSAFE, n);
            if (!unsafe) continue;
            for (Reference r : getReferencesTo(f.getEntryPoint())) {
                Function caller = fm.getFunctionContaining(r.getFromAddress());
                if (caller == null || (caller.isThunk() && in(UNSAFE, norm(caller.getName())))) continue;
                String key = n + "|" + caller.getName() + "|" + r.getFromAddress();
                unsafeCalls.computeIfAbsent(n, k -> new ArrayList<>());
                List<String> l = unsafeCalls.get(n);
                String item = caller.getName() + "@" + r.getFromAddress();
                if (!l.contains(item) && l.size() < 25) l.add(item);
                if (UNSAFE_HARD.contains(n.toLowerCase(Locale.ROOT)) && callersToDecomp.size() < 8) callersToDecomp.putIfAbsent(caller.getName(), caller);
            }
        }
        j.append(" \"functions\":{\"total\":").append(total).append(",\"external\":").append(ext).append(",\"thunks\":").append(thunk).append("},\n");
        j.append(" \"entry\":\"").append(esc(String.valueOf(p.getSymbolTable().getExternalEntryPointIterator().hasNext() ? p.getSymbolTable().getExternalEntryPointIterator().next() : ""))).append("\",\n");
        j.append(" \"api_categories\":{");
        boolean f1 = false;
        for (Map.Entry<String, Set<String>> e : apiHits.entrySet()) {
            if (f1) j.append(","); f1 = true;
            j.append("\"").append(e.getKey()).append("\":[");
            boolean f2 = false; for (String s : e.getValue()) { if (f2) j.append(","); f2 = true; j.append("\"").append(esc(s)).append("\""); }
            j.append("]");
        }
        j.append("},\n \"unsafe_calls\":{");
        f1 = false;
        for (Map.Entry<String, List<String>> e : unsafeCalls.entrySet()) {
            if (f1) j.append(","); f1 = true;
            j.append("\"").append(esc(e.getKey())).append("\":[");
            boolean f2 = false; for (String s : e.getValue()) { if (f2) j.append(","); f2 = true; j.append("\"").append(esc(s)).append("\""); }
            j.append("]");
        }
        j.append("},\n");

        // decompile callers of the unsafe functions so the human can read the actual code
        j.append(" \"decompiled\":[");
        f1 = false;
        if (!callersToDecomp.isEmpty()) {
            DecompInterface ifc = new DecompInterface();
            ifc.openProgram(p);
            for (Function c : callersToDecomp.values()) {
                try {
                    DecompileResults r = ifc.decompileFunction(c, 30, monitor);
                    if (r != null && r.decompileCompleted() && r.getDecompiledFunction() != null) {
                        String code = r.getDecompiledFunction().getC();
                        if (code.length() > 3000) code = code.substring(0, 3000) + "\n/* ... truncated ... */";
                        if (f1) j.append(","); f1 = true;
                        j.append("\n  {\"function\":\"").append(esc(c.getName())).append("\",\"address\":\"").append(c.getEntryPoint()).append("\",\"code\":\"").append(esc(code)).append("\"}");
                    }
                } catch (Exception ex) { }
            }
            ifc.dispose();
        }
        j.append("\n ],\n");

        // interesting strings
        String[] kw = { "http://", "https://", "cmd.exe", "powershell", "/bin/sh", "/bin/bash", "password", "passwd", "wget ", "curl ", "base64", "HKEY_", "\\Run", "/etc/shadow", ".onion", "-----BEGIN" };
        j.append(" \"strings\":[");
        f1 = false; int shown = 0;
        for (Data d : p.getListing().getDefinedData(true)) {
            if (shown >= 40) break;
            if (!d.hasStringValue()) continue;
            Object v = d.getValue(); if (v == null) continue;
            String s = v.toString(); String low = s.toLowerCase(Locale.ROOT);
            for (String k : kw) if (low.contains(k.toLowerCase(Locale.ROOT))) {
                if (f1) j.append(","); f1 = true; shown++;
                j.append("\n  \"").append(esc(s.length() > 160 ? s.substring(0, 160) : s)).append("\"");
                break;
            }
        }
        j.append("\n ],\n \"analysis_ok\":true\n}\n");
        try (Writer w = new OutputStreamWriter(new FileOutputStream(out), "UTF-8")) { w.write(j.toString()); }
        println("ACDS-REPORT written: " + out);
    }
}
