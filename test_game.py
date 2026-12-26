"""Run against a compiled game in isolated working directories."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

GAME = Path(os.getenv("GAME", "codebreaker.exe" if os.name == "nt" else "codebreaker")).resolve()
OLD = "3 2\n0 1 2 \n0 2 1 \n1 2\n"


class GameTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.save = self.root / "save_game.txt"
        self.scores = self.root / "highscores.txt"

    def play(self, actions):
        return subprocess.run([GAME], input="\n3\nAda Lovelace\n" + actions, text=True,
                              cwd=self.root, stdout=subprocess.PIPE,
                              check=True, timeout=5).stdout

    def test_old_save_and_history(self):
        self.save.write_text(OLD)
        out = self.play("2\n000\n12a\n01\n021\n345\n120\nq\ne")
        self.assertIn("Already tried", out)
        self.assertIn("#3  345", out)
        self.assertIn("Hits: 0   Near Hits: 3", out)
        out = self.play("2\nh\n012\nn\n3\ne")
        self.assertIn("#2  021", out)
        self.assertIn("in 5 attempts", out)
        self.assertIn("1.    5  Ada Lovelace", out)
        self.assertFalse(self.save.exists())

    def test_invalid_saves(self):
        for data in ["", "999999999999999999999 1", "6 1", "2 1", "3 -1",
                     OLD[:10], OLD.replace("0 1", "0 0"), OLD + "012\n",
                     OLD.replace("1 2\n", "1 0\n"), OLD + "x"*300]:
            self.save.write_text(data)
            self.assertIn("Invalid or incomplete", self.play("2\n"))
            self.assertEqual(data, self.save.read_text())

    def test_autosave_and_eof(self):
        for level in range(1, 5):
            self.play("junk\n1\n%d\ny\n" % level)
            digits = next(self.root.glob("*.sav")).read_text().splitlines()[3].split()
            self.assertEqual(len(set(digits)), level+2)
            self.assertIn("in 1 attempt.", self.play("2\n" + "".join(digits)))

    def test_large_scores(self):
        data = "bad\n1 Fake -1\n" + "2 " + "z"*500 + " 1\n"
        data += "".join(f"1 Player {i}\n" for i in range(3000, 0, -1))
        self.scores.write_text(data)
        out = self.play("3\n4\nn\ne")
        self.assertEqual(out.count("  Player\n"), 5)
        self.assertIn("5.    5  Player", out)
        self.assertNotIn("Fake", out)
        self.assertEqual(data, self.scores.read_text())
        self.play("4\ny\n")
        self.assertFalse(self.scores.exists())

    def test_protected_save(self):
        self.save.write_text(OLD)
        self.play("2\nq\n")
        self.save = next(self.root.glob("*.sav"))
        original = self.save.read_text()
        self.play("1\n2\nn\n")
        self.assertEqual(self.save.read_text(), original)
        self.save.with_suffix(".sav.tmp").write_text("busy")
        self.assertIn("autosave failed", self.play("2\n345\n"))
        self.assertEqual(self.save.read_text(), original)

    def test_history_limit(self):
        self.save.write_text(OLD)
        self.play("2\n" + "".join(f"{i}9{j}\n" for i in range(3) for j in range(3,8)))
        out = self.play("2\nh\n")
        self.assertNotIn("#7  ", out)
        self.assertIn("#8  ", out)
        self.assertIn("#17  ", out)


    def test_solver(self):
        for level, secret in enumerate(("902", "7380", "98760", "908172"), 1):
            with subprocess.Popen([GAME], cwd=self.root, text=True, stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE) as proc:
                proc.stdin.write(f"\n3\nAda\n9\n{level}\n")
                proc.stdin.flush()
                for turn in range(1, 50):
                    line = proc.stdout.readline()
                    while line and "possibilities" not in line:
                        line = proc.stdout.readline()
                    self.assertTrue(line)
                    guess = line.split("#")[-1].split()[1]
                    hits = sum(a == b for a, b in zip(secret, guess))
                    near = len(set(secret) & set(guess)) - hits
                    proc.stdin.write(f"{hits} {near}\n")
                    proc.stdin.flush()
                    if secret == guess:
                        self.assertIn("Solved", proc.communicate("n\ne\n", timeout=5)[0])
                        break
                else:
                    proc.kill()
                    self.fail("No solution")

    def test_contradiction(self):
        out = self.play("9\n1\n2 1\n3 0\nn\ne")
        self.assertIn("Inconsistent", out)
        self.assertIn("Solved 012", out)

    def test_profiles_and_hints(self):
        self.save.write_text(OLD)
        self.play("2\ni\nq\n")
        other = subprocess.run([GAME], cwd=self.root, input="\n3\nBob\n2\n1\n1\nq\n",
                               text=True, capture_output=True, check=True, timeout=5)
        self.assertIn("No saved game", other.stdout)
        out = self.play("2\n012\nn\n0\ne")
        self.assertIn("Known prefix: 0", out)
        self.assertIn("Easy personal best: 5", out)
        self.assertIn("First crack", out)
        self.assertEqual(len(list(self.root.glob("*.sav"))), 1)

    def test_duel_replay(self):
        out = self.play("8\n1\n000\n123\n123\ny\n456\n456\nn\ne")
        self.assertEqual(out.count("Code cracked"), 2)
        self.assertFalse(self.scores.exists())

    def test_challenge(self):
        self.play("7\n1\nq\n")
        path = next(self.root.glob("*.sav"))
        path.write_text("V2 10\n0 42\n3 0\n0 1 2\n")
        out = self.play("2\n" + "".join(f"9{i}8\n" for i in range(8))
                        + "789\n678\ny\nq\n0\ne")
        self.assertIn("Out of guesses", out)
        self.assertIn("Losses: 1", out)
        self.assertIn("0:42", out)
        self.assertTrue(path.read_text().startswith("V2 10"))


    def test_streak_and_history(self):
        self.play("7\n4\nq\n")
        slot = next(self.root.glob("*.sav"))
        log = slot.with_suffix(".log")
        log.write_text("3 5 0 10 1\n4 3 0 0 1\n5 10 0 10 1\n3 3 0 10 0\n")
        slot.write_text("V2 10\n0 15\n6 9\n0 1 2 3 4 5\n5 4 3 2 1 0\n0 6\n")
        out = self.play("2\n012345\nn\nh\n3\ne")
        self.assertIn("Challenge streak: 3  Best streak: 3", out)
        self.assertIn("Expert  | Challenge | Win", out)
        self.assertIn("Five-digit master", out)
        self.assertIn("Expert personal best: 10", out)
        self.assertIn("1.   10  Ada Lovelace", out)
        with log.open("a") as file:
            file.write("6 10 1 10 0\n4 3 0 0 1\n")
        self.assertIn("Challenge streak: 0  Best streak: 3", self.play("0\ne"))

    def test_long_input_and_bad_expert_save(self):
        self.save.write_text("7 0\n0 1 2 3 4 5 6\n")
        out = self.play("1"*5000 + "\n2\n8\n4\n012345\n012345\nn\ne")
        self.assertIn("too long", out)
        self.assertIn("Invalid or incomplete", out)
        self.assertIn("Code cracked", out)


    def test_welcome_and_menu(self):
        out = self.play("p\nd\n3\nH\nE\n")
        self.assertLess(out.index("WELCOME TO CODE BREAKER"), out.index("Press ENTER"))
        self.assertLess(out.index("Press ENTER"), out.index("Local player name"))
        keys = [out.index(f"[{key}]", out.index("[0]")) for key in "0123456789DHSE"]
        self.assertEqual(keys, sorted(keys))
        self.assertIn("[S]  Switch User\n   [E]  Exit", out)
        self.assertIn("Choose 0-9, D, H, S or E.", out)
        self.assertIn("DISPLAY", out)
        self.assertIn("PLAYER  /  Ada Lovelace", out)

    def test_switch_and_cancel(self):
        self.save.write_text(OLD)
        out = self.play("2\nq\nS\n3\nBob\n2\ns\n4\ns\n3\nAda Lovelace\n2\n012\nn\ne")
        self.assertIn("No saved game found.", out)
        self.assertEqual(out.count("CODE BREAKER   /   Bob"), 3)
        self.assertIn("NEW RECORD!", out)
        self.assertFalse(list(self.root.glob("*.sav*")))

    def test_display_preferences(self):
        self.play("D\n1\n2\n3\ne")
        out = self.play("D\n3\ne")
        self.assertEqual(out.count("[off]"), 2)
        (self.root / "display.cfg").write_text("1 99")
        self.assertEqual(self.play("D\n3\ne").count("[on]"), 2)

    def test_restore_backup(self):
        self.save.write_text(OLD)
        self.play("2\n345\nq\n")
        slot = next(self.root.glob("*.sav"))
        slot.write_text("V2 0\n")
        out = self.play("2\n012\nn\ne")
        self.assertIn("Recovered from backup", out)
        self.assertIn("in 4 attempts", out)
        self.assertFalse(list(self.root.glob("*.sav*")))

    def test_interrupted_write(self):
        self.play("1\n1\nq\n")
        slot = next(self.root.glob("*.sav"))
        temp = slot.with_suffix(".sav.tmp")
        temp.write_text("V2 0\n0 10\n" + OLD)
        self.assertIn("Recovered interrupted save", self.play("2\nq\n"))
        temp.write_text("V2 0\n0")
        slot.with_suffix(".sav.bak.tmp").write_text("interrupted")
        self.play("2\n345\nq\n")
        self.assertTrue(slot.with_suffix(".sav.partial").exists())
        self.assertFalse(temp.exists())
        self.assertEqual(slot.read_text(), slot.with_suffix(".sav.bak").read_text())

    def test_tied_score_is_not_new_record(self):
        for first in (True, False):
            self.save.write_text(OLD)
            out = self.play("2\ni\n012\nn\ne")
            self.assertEqual("NEW RECORD!" in out, first)
            self.assertIn("Personal best: 5", out)
            self.assertIn("Hints: 1 (+2)", out)


if __name__ == "__main__":
    unittest.main()
