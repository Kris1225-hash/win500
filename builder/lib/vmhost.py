#!/usr/bin/env python3
"""vmhost.py qm|pvesm|volpath ARGS... : the few Proxmox commands the builder uses, on plain QEMU.

Used when the host has no `qm`. Every VM is a directory, $VMDIR/<id>, with a `config` file in
`qm config` format; disks are sparse raw files in $VMDIR/images, generated ISOs go to $VMDIR/iso.
Volume ids look like Proxmox ones (store:name), and an absolute path is always a valid volume.
Environment: VMDIR, ACCEL (kvm|tcg), OVMF_CODE, OVMF_VARS, BRIDGE (empty = user-mode NAT).
"""
import base64, json, os, random, re, shutil, signal, socket, subprocess, sys, time

VMDIR = os.environ["VMDIR"]; ACCEL = os.environ.get("ACCEL", "kvm")
SLOW = 1 if ACCEL == "kvm" else 6
def fail(m): sys.exit("vmhost: " + m)
def vdir(i): return os.path.join(VMDIR, str(int(i)))
def vf(i, n): return os.path.join(vdir(i), n)

# ---------------------------------------------------------------- volumes
def volpath(v):
    if v.startswith("/"): return v
    name = v.split(":", 1)[1]
    return os.path.join(VMDIR, name if name.startswith("iso/") else "images/" + name)
def alloc(vmid, name, size):
    p = volpath("x:" + name); os.makedirs(os.path.dirname(p), exist_ok=True)
    if os.path.exists(p): fail("volume %s exists" % name)
    with open(p, "wb") as f: f.truncate(size)
def newdisk(vmid, store, gib):
    n = 0
    while os.path.exists(volpath("x:vm-%s-disk-%d.raw" % (vmid, n))): n += 1
    name = "vm-%s-disk-%d.raw" % (vmid, n); alloc(vmid, name, int(gib) << 30); return "%s:%s" % (store, name)

# ---------------------------------------------------------------- config
def load(i):
    if not os.path.exists(vf(i, "config")): sys.exit(2)
    return dict(l.rstrip("\n").split(": ", 1) for l in open(vf(i, "config")) if ": " in l)
def save(i, c):
    with open(vf(i, "config.new"), "w") as f: f.writelines("%s: %s\n" % kv for kv in sorted(c.items()))
    os.replace(vf(i, "config.new"), vf(i, "config"))
def opts(a):
    r = {}
    while a:
        k = a.pop(0)
        if not k.startswith("--"): fail("unexpected argument " + k)
        r[k[2:]] = a.pop(0)
    return r
def detach(i, c, k):          # like Proxmox: a VM's own disk that loses its slot stays in the config as unusedN
    v = c.pop(k, "").split(",")[0]
    if k.startswith("sata") and ":vm-%s-disk-" % i in v:
        n = 0
        while "unused%d" % n in c: n += 1
        c["unused%d" % n] = v
def setopts(i, c, o):
    for k in o.pop("delete", "").split(","): detach(i, c, k)
    for k, v in o.items():
        if k == "efidisk0":                       # the VM's own copy of the UEFI variables
            shutil.copyfile(os.environ["OVMF_VARS"], vf(i, "vars.fd")); v = "vars.fd"
        m = re.match(r"([\w-]+):(\d+)(,.*)?$", v)
        if m and k.startswith("sata"): v = newdisk(i, m[1], m[2]) + (m[3] or "")
        if c.get(k, "").split(",")[0] != v.split(",")[0]: detach(i, c, k)
        c[k] = v
    save(i, c)

# ---------------------------------------------------------------- processes
def pid(i):
    try:
        p = int(open(vf(i, "pid")).read())
        return p if vdir(i).encode() in open("/proc/%d/cmdline" % p, "rb").read() else 0
    except (OSError, ValueError): return 0
def waitstop(i, t):
    end = time.time() + t
    while pid(i):
        if time.time() > end: return False
        time.sleep(1)
    return True
def start(i):
    c = load(i)
    if pid(i): fail("VM %s is already running" % i)
    for s in ("qmp", "qga"):
        if os.path.exists(vf(i, s)): os.unlink(vf(i, s))
    order = c.get("boot", "").replace("order=", "").split(";")
    cpu = "host,hv_relaxed,hv_spinlocks=0x1fff,hv_vapic,hv_time" if ACCEL == "kvm" else "Nehalem,+3dnowprefetch"
    q = ["qemu-system-x86_64", "-name", c.get("name", "vm"), "-machine", "q35", "-accel", ACCEL + (",thread=multi" if ACCEL == "tcg" else ""),
         "-cpu", cpu, "-smp", c["cores"], "-m", c["memory"], "-rtc", "base=localtime", "-vga", "std", "-display", "none",
         "-vnc", "127.0.0.1:%d" % int(i), "-usb", "-device", "usb-tablet",
         "-drive", "if=pflash,unit=0,format=raw,readonly=on,file=" + os.environ["OVMF_CODE"],
         "-drive", "if=pflash,unit=1,format=raw,file=" + vf(i, "vars.fd"),
         "-qmp", "unix:%s,server=on,wait=off" % vf(i, "qmp"), "-pidfile", vf(i, "pid"), "-daemonize"]
    br = os.environ.get("BRIDGE", "")
    q += ["-netdev", "bridge,id=n0,br=" + br if br else "user,id=n0", "-device", "e1000e,netdev=n0,mac=" + c["mac"]]
    port = 0
    for k in sorted(k for k in c if re.match(r"(sata|ide)\d$", k)):
        vol, *rest = c[k].split(","); cd = "media=cdrom" in rest
        q += ["-drive", "if=none,id=d%s,format=raw,file=%s,%s" % (k, volpath(vol).replace(",", ",,"), "media=cdrom,readonly=on" if cd else "cache=unsafe,discard=unmap"),
              "-device", "ide-%s,drive=d%s,bus=ide.%d%s" % ("cd" if cd else "hd", k, port, ",bootindex=%d" % order.index(k) if k in order else "")]
        port += 1
    if c.get("agent", "0") != "0":
        q += ["-device", "virtio-serial-pci", "-chardev", "socket,id=qga0,server=on,wait=off,path=" + vf(i, "qga"),
              "-device", "virtserialport,chardev=qga0,name=org.qemu.guest_agent.0"]
    r = subprocess.run(q); sys.exit(r.returncode)
def rpc(path, setup, cmd, args, timeout):
    s = socket.socket(socket.AF_UNIX); s.settimeout(timeout); s.connect(path); f = s.makefile("rwb")
    def call(ex, a, want=None):
        f.write(json.dumps({"execute": ex, "arguments": a} if a else {"execute": ex}).encode() + b"\n"); f.flush()
        while True:
            l = f.readline()
            if not l: raise OSError("closed")
            r = json.loads(l.lstrip(b"\xff"))
            if "error" in r: raise OSError(r["error"].get("desc", "error"))
            if "return" in r and (want is None or r["return"] == want): return r["return"]
    # nobody home (QEMU accepts the connection even if the agent is dead) is not the same as a command
    # that was sent and got no answer: only the second one is a TimeoutError
    try: setup(f, call)
    except TimeoutError: raise ConnectionError("no answer on " + path)
    return call(cmd, args)
def qmp(i, cmd, **a):
    return rpc(vf(i, "qmp"), lambda f, call: (f.readline(), call("qmp_capabilities", None)), cmd, a, 20)
def qga(i, cmd, **a):
    sid = random.randint(1, 2**31)
    return rpc(vf(i, "qga"), lambda f, call: call("guest-sync", {"id": sid}, sid), cmd, a, 5 * SLOW)

def shutdown(i, timeout):
    # the VM can be gone before it answers, so errors here mean nothing: only waitstop decides
    try: qga(i, "guest-shutdown")
    except TimeoutError: pass                     # sent, no answer: normal for this command
    except (OSError, ValueError):                 # no agent, or a dead one: ACPI
        try: qmp(i, "system_powerdown")
        except (OSError, ValueError): pass
    waitstop(i, timeout * SLOW) or fail("shutdown timed out")

# ---------------------------------------------------------------- commands
def main_qm(a):
    sub = a.pop(0)
    if sub == "guest": sub = "guest " + a.pop(0)
    if sub == "disk": sub = "disk " + a.pop(0)
    i = a.pop(0)
    if sub == "create":
        if os.path.exists(vf(i, "config")): fail("VM %s exists" % i)
        os.makedirs(vdir(i), exist_ok=True)
        setopts(i, {"mac": "52:54:00:%02x:%02x:%02x" % tuple(random.randbytes(3))}, opts(a)); return
    c = load(i)
    if sub == "set": setopts(i, c, opts(a))
    elif sub == "config": print("".join("%s: %s\n" % kv for kv in sorted(c.items())), end="")
    elif sub == "status": print("status: " + ("running" if pid(i) else "stopped"))
    elif sub == "start": start(i)
    elif sub == "stop":
        p = pid(i)
        try: p and os.kill(p, signal.SIGTERM)
        except ProcessLookupError: pass
        waitstop(i, 30) or fail("VM %s did not stop" % i)
    elif sub == "shutdown": shutdown(i, int(opts(a).get("timeout", 60)))
    elif sub == "reboot": shutdown(i, 300); start(i)          # down and up again like Proxmox, so nobody talks to the old session
    elif sub == "destroy":
        if pid(i): fail("VM %s is running" % i)
        for k, v in c.items():
            v = v.split(",")[0]
            if re.match(r"(sata|unused)\d+$", k) and ":vm-%s-disk-" % i in v and os.path.exists(volpath(v)): os.unlink(volpath(v))
        shutil.rmtree(vdir(i))
    elif sub == "sendkey": qmp(i, "human-monitor-command", **{"command-line": "sendkey " + a[0]})
    elif sub == "agent": qga(i, "guest-" + a[0])
    elif sub == "guest cmd":
        try: print(json.dumps(qga(i, "guest-" + a[0])))
        except TimeoutError:
            if a[0] != "shutdown": raise
    elif sub == "guest exec":
        a = a[a.index("--") + 1:]; print(json.dumps(qga(i, "guest-exec", path=a[0], arg=a[1:], **{"capture-output": True})))
    elif sub == "guest exec-status":
        r = qga(i, "guest-exec-status", pid=int(a[0]))
        for k in ("out-data", "err-data"):
            if k in r: r[k] = base64.b64decode(r[k]).decode("utf-8", "replace")
        print(json.dumps(r))
    elif sub == "disk unlink":
        for k in opts(a)["idlist"].split(","): os.unlink(volpath(c.pop(k).split(",")[0]))
        save(i, c)
    else: fail("%s: not supported on plain QEMU" % sub)

def main_pvesm(a):
    sub = a.pop(0)
    if sub == "status": print("Name Type Status\n%s dir active" % a[1])
    elif sub == "list":
        d = os.path.join(VMDIR, "images")
        for f in sorted(os.listdir(d) if os.path.isdir(d) else []):
            if f.startswith("vm-%s-" % a[2]): print("%s:%s raw images" % (a[0], f))
    elif sub == "alloc":
        alloc(a[1], a[2], int(a[3].rstrip("M")) << 20); print("successfully created '%s:%s'" % (a[0], a[2]))
    elif sub == "free": os.unlink(volpath(a[0]))
    else: fail("pvesm %s: not supported" % sub)

what = sys.argv[1]
try:
    if what == "volpath": print(volpath(sys.argv[2]))
    else: {"qm": main_qm, "pvesm": main_pvesm}[what](sys.argv[2:])
except (OSError, json.JSONDecodeError) as e: fail(str(e))
