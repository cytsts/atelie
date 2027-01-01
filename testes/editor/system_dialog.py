# SPDX-License-Identifier: MIT
"""A janela de arquivos do sistema, contra um portal de mentira num D-Bus só deste teste: nenhuma janela abre. O que se pede chega certo, a escolha e a
desistência voltam, e sem portal, sem D-Bus ou com ATELIE_SEM_CAIXA a resposta é que falta. Uso: system_dialog.py <atelie_system_dialog_test>"""
import os, shutil, subprocess, sys, tempfile

try:
    import gi
    from gi.repository import Gio, GLib
except ImportError:
    gi = None
    if os.path.exists("/usr/bin/python3") and "ATELIE_DE_NOVO" not in os.environ:  # o gi é do Python do sistema, e o do teste pode ser outro
        os.execve("/usr/bin/python3", ["python3", "-B", *sys.argv], os.environ | {"ATELIE_DE_NOVO": "1"})
if not gi or not shutil.which("dbus-daemon"):
    print("pulado: falta o dbus-daemon ou o python3-gi"), sys.exit(77)
program = sys.argv[1]
SEEN, ANSWER = [], {}
ABOUT = """<node><interface name="org.freedesktop.portal.FileChooser"><property name="version" type="u" access="read"/>
<method name="OpenFile"><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="a{sv}" direction="in"/><arg type="o" direction="out"/></method>
<method name="SaveFile"><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="a{sv}" direction="in"/><arg type="o" direction="out"/></method></interface></node>"""


def asked(bus, sender, _path, _interface, method, given, call):
    parent, title, options = given.unpack()
    SEEN.append((method, parent, title, options))
    request = f"/org/freedesktop/portal/desktop/request/{sender[1:].replace('.', '_')}/{options['handle_token']}"
    call.return_value(GLib.Variant("(o)", (request,)))
    code, files = ANSWER["now"]
    bus.emit_signal(sender, request, "org.freedesktop.portal.Request", "Response", GLib.Variant("(ua{sv})", (code, {"uris": GLib.Variant("as", files)})))


def run(address, *args, **more):
    here = {k: v for k, v in os.environ.items() if k not in ("ATELIE_SEM_CAIXA", "DISPLAY", "WAYLAND_DISPLAY")} | {"DBUS_SESSION_BUS_ADDRESS": address} | more
    running = subprocess.Popen([program, *args], env=here, stdout=subprocess.PIPE, text=True)
    while running.poll() is None:
        GLib.MainContext.default().iteration(False)
    assert running.returncode == 0, running.returncode
    return running.stdout.read().strip()


with tempfile.TemporaryDirectory() as folder:
    with open(f"{folder}/so-nosso.conf", "w") as own:      # sem pasta de serviços: nada do sistema sobe por aqui
        own.write(f'<busconfig><type>session</type><listen>unix:dir={folder}</listen><policy context="default"><allow send_destination="*"/><allow eavesdrop="true"/><allow own="*"/></policy></busconfig>')
    daemon = subprocess.Popen(["dbus-daemon", f"--config-file={folder}/so-nosso.conf", "--nofork", "--print-address"], stdout=subprocess.PIPE, text=True)
    try:
        address = daemon.stdout.readline().strip()
        assert run(address, "pasta", "Abrir", folder, "-").startswith("falta "), "sem portal no D-Bus, falta"
        bus = Gio.DBusConnection.new_for_address_sync(address, Gio.DBusConnectionFlags.AUTHENTICATION_CLIENT | Gio.DBusConnectionFlags.MESSAGE_BUS_CONNECTION, None, None)
        bus.set_exit_on_close(False)
        bus.register_object("/org/freedesktop/portal/desktop", Gio.DBusNodeInfo.new_for_xml(ABOUT).interfaces[0], asked, lambda *_: GLib.Variant("u", 4), None)
        bus.call_sync("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "RequestName", GLib.Variant("(su)", ("org.freedesktop.portal.Desktop", 4)), None, 0, -1, None)
        ANSWER["now"] = (0, ["file:///tmp/meu%20jogo%20%C3%A9"])
        said = run(address, "pasta", "Abrir projeto", folder, "-")
        assert said == "escolheu /tmp/meu jogo é", said
        method, parent, title, options = SEEN[-1]
        assert (method, parent.lower(), title, options["directory"]) == ("OpenFile", "x11:abc", "Abrir projeto", True), SEEN[-1]
        assert bytes(options["current_folder"]).rstrip(b"\0").decode() == folder, options
        ANSWER["now"] = (0, ["file:///tmp/vila.cena.toml"])
        said = run(address, "guardar", "Guardar", folder, "vila.cena.toml")
        assert said == "escolheu /tmp/vila.cena.toml" and SEEN[-1][0] == "SaveFile" and SEEN[-1][3]["current_name"] == "vila.cena.toml", (said, SEEN[-1])
        ANSWER["now"] = (1, [])
        said = run(address, "pasta", "Abrir", folder, "-")
        assert said.startswith("desistiu"), said
        before = len(SEEN)
        assert run(address, "pasta", "Abrir", folder, "-", ATELIE_SEM_CAIXA="1").startswith("falta") and len(SEEN) == before, "nos testes, nem se pergunta"
    finally:
        daemon.terminate(), daemon.wait()
    assert run(f"unix:path={folder}/nada", "pasta", "Abrir", folder, "-").startswith("falta "), "sem D-Bus, falta"
print("a janela do sistema recebe o pedido certo, e a escolha, a desistência e a falta dela voltam")
