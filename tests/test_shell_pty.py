#!/usr/bin/env python3
"""PTY checks for the POSIX interactive shell and its line editor.

Usage: test_shell_pty.py <vvv> <VVV.fbk> <workdir>
Run by CTest on Linux; the environment already points Firebird at the
bundled runtime.
"""

import fcntl
import os
import pty
import re
import select
import shutil
import struct
import subprocess
import sys
import termios
import time


class Session:
    def __init__(self, binary, catalog, cwd, cols=100, rows=30):
        master, slave = pty.openpty()
        fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", rows, cols, 0, 0))
        self.proc = subprocess.Popen(
            [binary, "shell", catalog],
            cwd=cwd,
            stdin=slave,
            stdout=slave,
            stderr=slave,
            close_fds=True,
            start_new_session=True,
        )
        os.close(slave)
        self.master = master

    def read(self, quiet=0.15, timeout=5.0):
        end = time.time() + timeout
        last = time.time()
        out = b""
        while time.time() < end:
            ready, _, _ = select.select([self.master], [], [], 0.05)
            if ready:
                try:
                    data = os.read(self.master, 65536)
                except OSError:
                    break
                if not data:
                    break
                out += data
                last = time.time()
            elif time.time() - last > quiet:
                break
        return out

    def wait_prompt(self, timeout=5.0):
        end = time.time() + timeout
        out = b""
        while time.time() < end:
            out += self.read(quiet=0.08, timeout=0.3)
            if re.search(r"> $", clean(out)):
                return out
        raise AssertionError("prompt not shown: %r" % clean(out))

    def send(self, data, quiet=0.15):
        if isinstance(data, str):
            data = data.encode("utf-8")
        os.write(self.master, data)
        return self.read(quiet=quiet)

    def resize(self, cols, rows=30):
        fcntl.ioctl(self.master, termios.TIOCSWINSZ, struct.pack("HHHH", rows, cols, 0, 0))

    def wait_exit(self, timeout=5.0):
        end = time.time() + timeout
        while time.time() < end:
            self.read(quiet=0.05, timeout=0.1)
            rc = self.proc.poll()
            if rc is not None:
                self.read(quiet=0.05, timeout=0.2)
                return rc
        return None

    def close(self):
        try:
            if self.proc.poll() is None:
                self.proc.kill()
                self.proc.wait()
        finally:
            try:
                os.close(self.master)
            except OSError:
                pass


def clean(data):
    text = data.decode("utf-8", "replace")
    return re.sub(r"\x1b\[[0-9;?]*[A-Za-z]", "", text)


def fail(message):
    raise AssertionError(message)


def main():
    if len(sys.argv) != 4:
        print(__doc__, file=sys.stderr)
        return 2
    binary, template, workdir = sys.argv[1:4]
    shutil.rmtree(workdir, ignore_errors=True)
    os.makedirs(os.path.join(workdir, "work dir"))
    os.makedirs(os.path.join(workdir, "quote \"vol\""))
    os.makedirs(os.path.join(workdir, "Söme Ordner"))
    files = [
        os.path.join(workdir, "work dir", "alpha.txt"),
        os.path.join(workdir, "quote \"vol\"", "quoted.txt"),
        os.path.join(workdir, "Söme Ordner", "Übung.txt"),
    ]
    for path in files:
        with open(path, "w", encoding="utf-8") as handle:
            handle.write("x")

    def run(*args, expect=0, input_text=None):
        result = subprocess.run(
            [binary] + list(args),
            cwd=workdir,
            input=None if input_text is None else input_text.encode("utf-8"),
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            timeout=60,
        )
        if result.returncode != expect:
            fail("%r exited %d (expected %d): %s" % (
                args, result.returncode, expect, result.stderr.decode("utf-8", "replace")))
        return result.stdout.decode("utf-8", "replace"), result.stderr.decode("utf-8", "replace")

    catalog = os.path.join(workdir, "shell.vvv")
    run("restore", template, catalog)
    run("catalog", catalog, "work dir", "--volume-name", "Space Vol")
    run("catalog", catalog, "quote \"vol\"", "--volume-name", "quote \"vol\"")
    run("catalog", catalog, "Söme Ordner", "--volume-name", "Musik König")

    # POSIX shell quoting: single quotes, backslash escapes and embedded double quotes
    lines = [
        "cd 'Space Vol'",
        "pwd",
        "cd ..",
        "cd Space\\ Vol",
        "pwd",
        "cd ..",
        "cd \"quote \\\"vol\\\"\"",
        "pwd",
        "exit",
    ]
    out, err = run("shell", catalog, input_text="\n".join(lines) + "\n")
    if out.count("Space Vol") != 2 or 'quote "vol"' not in out:
        fail("POSIX quoting output: stdout=%r stderr=%r" % (out, err))

    # newline translation and completion of a name containing a double quote
    session = Session(binary, catalog, workdir)
    try:
        session.wait_prompt()
        raw = session.send("pwd\r", quiet=0.25)
        if b"\r\r\n" in raw:
            fail("shell wrote CR CR LF: %r" % raw)
        if not re.search(r"/\r?\n", clean(raw)):
            fail("pwd output missing: %r" % clean(raw))
        out = session.send("cd quote", quiet=0.15)
        out += session.send("\t", quiet=0.25)
        out += session.send("\r", quiet=0.25)
        out += session.send("pwd\r", quiet=0.25)
        if 'quote "vol"' not in clean(out) or "Volume name not found" in clean(out):
            fail("completion for an embedded quote failed: %r" % clean(out[-300:]))
        session.send("exit\r", quiet=0.1)
        session.wait_exit()
    finally:
        session.close()

    # Ctrl+D: empty line ends the shell; end of a non-empty line does nothing;
    # in the middle of a line it deletes under the cursor
    session = Session(binary, catalog, workdir)
    try:
        session.wait_prompt()
        session.send("\x04", quiet=0.15)
        if session.wait_exit() != 0:
            fail("Ctrl+D on an empty line did not leave the shell cleanly")
    finally:
        session.close()

    session = Session(binary, catalog, workdir)
    try:
        session.wait_prompt()
        session.send("pwd", quiet=0.1)
        session.send("\x04", quiet=0.1)
        out = session.send("\r", quiet=0.2)
        if "Unknown command" in clean(out) or not re.search(r"/\r?\n", clean(out)):
            fail("Ctrl+D at the end of a non-empty line discarded it: %r" % clean(out))
        session.send("exit\r", quiet=0.1)
        if session.wait_exit() != 0:
            fail("shell did not stay alive after Ctrl+D")
    finally:
        session.close()

    session = Session(binary, catalog, workdir)
    try:
        session.wait_prompt()
        out = session.send("pwdx\x1b[D\x04\r", quiet=0.25)
        if "Unknown command" in clean(out) or not re.search(r"/\r?\n", clean(out)):
            fail("Ctrl+D mid-line did not delete the character under the cursor: %r" % clean(out))
        session.send("exit\r", quiet=0.1)
        session.wait_exit()
    finally:
        session.close()

    # horizontal scrolling at 30 columns
    session = Session(binary, catalog, workdir, cols=30)
    try:
        session.wait_prompt()
        out = session.send("x" * 60, quiet=0.3)
        visible = clean(out)
        widest = 0
        for segment in visible.split("\r"):
            match = re.match(r"[^\b\r\n]*", segment)
            widest = max(widest, len(match.group(0)))
        if widest > 29:
            fail("line was not clipped to the terminal width: %d cells" % widest)
        out = session.send("\x15pwd\r", quiet=0.25)
        if not re.search(r"/\r?\n", clean(out)):
            fail("shell failed after editing a long line: %r" % clean(out))
        session.send("exit\r", quiet=0.1)
        session.wait_exit()
    finally:
        session.close()

    # a window resize triggers a clipped redraw
    session = Session(binary, catalog, workdir, cols=80)
    try:
        session.wait_prompt()
        session.send("pwd", quiet=0.15)
        session.resize(20)
        time.sleep(0.05)
        out = clean(session.read(quiet=0.15, timeout=1.0))
        if not out:
            fail("resize did not trigger a redraw")
        clipped = False
        for segment in out.split("\r"):
            if "pwd" in segment:
                match = re.match(r"[^\b\r\n]*", segment)
                if len(match.group(0)) <= 19:
                    clipped = True
        if not clipped:
            fail("resize redraw was not clipped to the new width: %r" % out)
        out = session.send("\r", quiet=0.25)
        if not re.search(r"/\r?\n", clean(out)):
            fail("line could not be submitted after a resize: %r" % clean(out))
        session.send("exit\r", quiet=0.1)
        session.wait_exit()
    finally:
        session.close()

    # Unicode input and output in a narrow terminal
    session = Session(binary, catalog, workdir, cols=30)
    try:
        session.wait_prompt()
        out = session.send("cd \"Musik König\"\rpwd\r", quiet=0.25)
        if not re.search(r"Musik König\r?\n", clean(out)):
            fail("Unicode cd/pwd failed in a narrow terminal: %r" % clean(out))
        session.send("exit\r", quiet=0.1)
        session.wait_exit()
    finally:
        session.close()

    print("shell PTY tests passed")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except AssertionError as error:
        print("FAIL:", error, file=sys.stderr)
        sys.exit(1)
