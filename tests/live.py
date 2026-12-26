"""Opt-in smoke test against the configured service. Use a temporary test name."""
import os
import secrets
import subprocess
import tempfile
from pathlib import Path

exe = Path(os.environ.get("GAME", "codebreaker")).resolve()
user = "cbtest_" + secrets.token_hex(10)
password = secrets.token_hex(18)
print("Test account", user, flush=True)


def play(directory, actions, expected):
    result = subprocess.run([exe], cwd=directory, text=True, input="\n"+actions,
                            capture_output=True, timeout=90, check=True)
    if password in result.stdout or expected not in result.stdout:
        raise RuntimeError("Failed check: "+expected)
    print("Verified", expected)


with tempfile.TemporaryDirectory() as first, tempfile.TemporaryDirectory() as second:
    login = f"1\n{user}\n{password}\n"
    signup = f"2\n{user}\n{password}\n{password}\n"
    play(first, signup+"7\n1\ni\nq\nE\n", "Known prefix:")
    play(second, signup.replace(user, user.upper())+"4\n", "Username already taken")
    play(second, login+"2\nq\n5\n4\n", "Known prefix:")
    play(first, login+"2\nq\nE\n", "10 guesses left")
    play(second, f"1\n{user}\nwrong-password\n4\n", "Incorrect username or password")
