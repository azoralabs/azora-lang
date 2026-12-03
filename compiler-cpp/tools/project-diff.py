#!/usr/bin/env python3
"""Compares `azora new|build|run|test|add|remove` of two command lines.

  tools/project-diff.py <reference azora> <azora> [<scenario>...]

SHOW=1 also prints what each command of the reference did.

Runs each scenario below with each program, in the same freshly made directory,
and compares what every command prints, its exit status, and the files it leaves
(manifests, lockfiles, LLVM text). Git dependencies use repositories made in that
directory, with fixed authors and dates so commits are the same for both runs.
Exits non-zero when anything differs.
"""
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.join(os.path.realpath(tempfile.gettempdir()), "azora-project-diff")
GIT = next((g for g in (os.environ.get("AZORA_GIT"), "/usr/bin/git", "git") if g and subprocess.run([g, "--version"], capture_output=True).returncode == 0), None)
ENVIRONMENT = {
    **os.environ,
    "AZORA_HOME": os.path.join(ROOT, "home"),
    "GIT_CONFIG_GLOBAL": "/dev/null",
    "GIT_CONFIG_SYSTEM": "/dev/null",
    "GIT_AUTHOR_NAME": "azora",
    "GIT_AUTHOR_EMAIL": "azora@example.org",
    "GIT_COMMITTER_NAME": "azora",
    "GIT_COMMITTER_EMAIL": "azora@example.org",
    "GIT_AUTHOR_DATE": "2026-01-01T00:00:00Z",
    "GIT_COMMITTER_DATE": "2026-01-01T00:00:00Z",
    "JAVA_OPTS": "-Xss8m",
}


def library(name, module, function, value, extra=""):
    path = module.replace(".", "/").split("/")[-1]
    return {
        "azora.azon": f'package: {{ name: "{name}" version: "0.2.0" module: "{module}" }}\n{extra}',
        f"src/{path}.az": f'module {module}\n\nfunc {function}(): String = "{value}"\n',
    }


def project(name, dependencies, main, extra=""):
    return {
        "azora.azon": f'project: {{ name: "{name}" version: "0.1.0" entry: "main.az" src: "src" }}\ndependencies: {{\n{dependencies}}}\n{extra}',
        "src/main.az": main,
    }


def under(prefix, files):
    return {f"{prefix}/{path}": text for path, text in files.items()}


GREETER = 'import std.io\nimport words\n\nfunc main() {\n    println(word())\n}\n\ntest "a word" {\n    assert word() == "hello" panic "wrong word"\n}\n'
FILES, RUN, GITS = "files", "run", "git"


def write(files):
    return (FILES, files)


def azora(directory, *arguments):
    return (RUN, directory, arguments)


def git(directory, *arguments):
    return (GITS, directory, arguments)


def repository(at, files):
    return [write(under(at, files)), git(at, "init", "--quiet", "--initial-branch=main"), git(at, "add", "."), git(at, "commit", "--quiet", "-m", "first")]


URL = f"file://{ROOT}/words.git-src"
WORDS = library("words", "words", "word", "hello")


def words(value):
    return library("words", "words", "word", value)


SCENARIOS = {
    "new": [
        azora(".", "new", "game"),
        azora("game", "build"),
        azora("game", "run"),
        azora("game", "run", "--debug", "--", "a", "b c"),
        azora("game", "test"),
        azora("game", "test", "--llvm"),
        azora(".", "build", "--project", "game", "--debug"),
        azora(".", "new", "game"),
        azora(".", "new"),
        azora(".", "new", "Game"),
        azora(".", "new", "9x"),
        azora(".", "new", "--force", "my-game_2"),
        azora(".", "build", "--project"),
        azora(".", "build", "--project", "nowhere"),
        azora(".", "build"),
        azora("game", "build", "--target", "linux"),
        azora("game", "test", "--target=linux"),
        azora("game", "run", "--", "--target"),
    ],
    "paths": [
        write(under("words", WORDS)),
        write(under("app", project("app", '    words: { path: "../words" }\n', GREETER))),
        azora("app", "build"),
        azora("app", "run"),
        azora("app", "test"),
        azora("app", "test", "--llvm"),
        azora("words", "build"),
        azora("words", "run"),
        azora("words", "test"),
        azora("app", "remove", "words"),
        azora("app", "remove", "nothing"),
        azora("app", "remove"),
        azora("app", "build"),
        azora("app", "add", "words", "--path", "../words"),
        azora("app", "add", "--path", "../words", "words"),
        azora("app", "add", "missing", "--path", "../missing"),
        azora("app", "add", "other", "--path", "../words"),
        azora("app", "add", "words"),
        azora("app", "add"),
        azora("app", "add", "Words", "--path", "../words"),
        azora("app", "add", "words", "--path", "../words", "--git", "x"),
        azora("app", "add", "words", "--path", "../words", "--tag", "x"),
        azora("app", "add", "words", "--git", "x", "--tag", "x", "--rev", "y"),
        azora("app", "add", "words", "--path"),
        azora("app", "run"),
        azora(".", "add", "words", "--path", "words"),
    ],
    "layouts": [
        write(under("words", WORDS)),
        write({"a/azora.azon": 'project: { name: "a" }\n', "a/src/main.az": "func main() {}\n"}),
        azora("a", "add", "words", "--path", "../words"),
        write({"b/azora.azon": '// kept\n{\n  "project": {"name": "b", "version": 3},\n  "dependencies": {"x": {"path": "../x"}, "words": {"path": "../words"}}\n}\n', "b/src/main.az": "func main() {}\n"}),
        azora("b", "remove", "words"),
        azora("b", "remove", "x"),
        azora("b", "add", "words", "--path", "../words"),
        write({"c/azora.azon": '{ project: { name: "c" } }', "c/src/main.az": "func main() {}\n"}),
        azora("c", "add", "words", "--path", "../words"),
        write({"d/azora.azon": 'project: { name: "d" }\ndependencies: {\n\t# kept\n\twords: { path: "../words" }, // gone\n\té: { path: "../é" }\n}\n', "d/src/main.az": "func main() {}\n"}),
        write(under("é", library("é", "words.accent", "accent", "é"))),
        azora("d", "build"),
        azora("d", "remove", "words"),
        azora("d", "add", "words", "--path", "../words"),
        write({"e/azora.azon": 'project: { name: "e" }\ndependencies: { words: { path: "../words" } }\n', "e/src/main.az": "func main() {}\n"}),
        azora("e", "remove", "words"),
        azora("e", "add", "words", "--path", "../words"),
    ],
    "manifests": [
        step
        for index, manifest in enumerate(
            [
                "",
                "project",
                "project: ",
                'project: { name: "x"',
                'project: { name: "x" } }',
                "project: [ 1, 2",
                'project: { version: "1" }',
                'project: { name: "x" }\npackage: { name: "y" }',
                '{ project: { name: "x" } } tail',
                'project: { name: "x" } /* open',
                'project: { name: "unclosed',
                'project: { name: "x\\u12" }',
                'project: { name: "\\u0078\\n\\t\\r\\"\\\\" }',
                'project: { name: x version: 1.5 entry: other.az }',
                'project: { name: x src: sources }',
                'package: { name: "x" }',
                'package: { name: "x" version: "1" }\nmembers: []',
                'workspace: {}',
                'members: ["a"]',
                'members: ["here"]\npackage: { authors: ["b"] }',
                'project: { name: x }\ndependencies: { y: 3 }',
                'project: { name: x }\ndependencies: { y: {} }',
                'project: { name: x }\ndependencies: { y: { path: "a" git: "b" } }',
                'project: { name: x }\ndependencies: { y: { git: "b" tag: "1" rev: "2" } }',
                'project: { name: x }\ndependencies: { y: { path: "nowhere" } }',
                'project: { name: x }\n: 3',
                'project { name: x }',
                'project: { name: x }\n§',
                'a: @',
                'a: -1.5e+3_0 b: true c: false d: null e: [1, "2", x] project: { name: x }',
                'project: { name: x }\nnative: { frameworks: ["Foundation"] libs: ["z"] sources: ["c/one.c"] }',
                'project: { name: x }\nnative: { libs: ["nolibrarylikethis"] }',
            ]
        )
        for step in (
            write({f"m{index}/azora.azon": manifest, f"m{index}/src/main.az": "import std.io\n\nfunc main() { println(1) }\n", f"m{index}/c/one.c": "int one(void) { return 1; }\n"}),
            azora(f"m{index}", "build"),
            azora(f"m{index}", "run"),
        )
    ],
    "graphs": [
        write(under("a", library("a", "a", "fa", "a", 'dependencies: { b: { path: "../b" } }\n'))),
        write(under("b", library("b", "b", "fb", "b", 'dependencies: { a: { path: "../a" } }\n'))),
        write(under("cycle", project("cycle", '    a: { path: "../a" }\n', "func main() {}\n"))),
        azora("cycle", "build"),
        write(under("w1", words("one"))),
        write(under("w2", words("two"))),
        write(under("user", library("user", "user", "used", "u", 'dependencies: { words: { path: "../w2" } }\n'))),
        write(under("two", project("two", '    words: { path: "../w1" }\n    user: { path: "../user" }\n', "func main() {}\n"))),
        azora("two", "build"),
        write(under("broken", library("broken", "broken", "f", "v"))),
        write({"broken/src/more.az": "module broken.more\n\nfunc g(): Int = missing()\n"}),
        azora("broken", "build"),
        azora("broken", "test"),
        write({"broken/src/more.az": 'module broken.more\n\nfunc g(): Int = 1\n\ntest "fails" {\n    assert g() == 2 panic "not two"\n}\n\ntest "passes" {\n    assert g() == 1 panic "not one"\n}\n'}),
        azora("broken", "build"),
        azora("broken", "test"),
        azora("broken", "test", "--llvm"),
        write(under("bad", project("bad", "", 'func main() {\n    var x: Int = "no"\n}\n\ntest "t" {}\n'))),
        azora("bad", "build"),
        azora("bad", "run"),
        azora("bad", "test"),
        write(under("exits", project("exits", "", 'import std.io\n\nfunc main() {\n    println("before")\n    panic "stopped"\n}\n'))),
        azora("exits", "run"),
        write({"locked/azora.lock": "version: 2\n"}),
        write(under("locked", project("locked", "", "func main() {}\n"))),
        azora("locked", "build"),
        write({"locked/azora.lock": "version: 1\npackages: [ 3 ]\n"}),
        azora("locked", "build"),
        write({"locked/azora.lock": "version: 1\npackages: [ { name: x } ]\n"}),
        azora("locked", "build"),
        write({"locked/azora.lock": "version: 1\npackages: [ { source: x } ]\n"}),
        azora("locked", "build"),
        write({"locked/azora.lock": "version: 1\npackages: [ { name: old source: path } ]\n"}),
        azora("locked", "build"),
    ],
    "workspaces": [
        write({"workspace.azon": 'workspace: { members: ["words", "app", "tools"] }\npackage: { authors: ["a"] }\n'}),
        write(under("words", WORDS)),
        write(under("app", project("app", '    words: { path: "../words" }\n', GREETER))),
        write(under("tools", project("tools", '    words: { path: "../words" }\n', GREETER))),
        azora(".", "build"),
        azora(".", "test"),
        azora(".", "run"),
        azora("app", "run"),
        azora(".", "run", "--project", "tools"),
        azora(".", "add", "words", "--path", "words"),
        azora(".", "remove", "words"),
        azora("app", "remove", "words"),
        azora("app", "build"),
        azora("tools", "build"),
        write(under("other", words("other"))),
        write({"app/azora.azon": 'project: { name: "app" }\ndependencies: { words: { path: "../other" } }\n'}),
        azora(".", "build"),
        write({"workspace.azon": 'workspace: { members: ["words", "gone"] }\n'}),
        azora(".", "build"),
        azora("words", "build"),
    ],
    "git": repository("words.git-src", WORDS)
    + [
        write(under("app", project("app", "", GREETER))),
        azora("app", "add", "words", "--git", URL),
        azora("app", "run"),
        azora("app", "test"),
        write(under("words.git-src", words("later"))),
        git("words.git-src", "commit", "--quiet", "-am", "second"),
        git("words.git-src", "tag", "v2"),
        azora("app", "run"),
        azora("app", "build", "--update"),
        azora("app", "run"),
        azora("app", "add", "words", "--git", URL, "--tag", "v2"),
        azora("app", "add", "words", "--git", URL, "--tag", "v3"),
        azora("app", "add", "words", "--git", URL, "--branch", "main"),
        azora("app", "add", "words", "--git", URL, "--rev", "v2"),
        azora("app", "add", "nothere", "--git", URL),
        azora("app", "add", "words", "--git", f"file://{ROOT}/no-such-repository"),
        azora("app", "run"),
        write({"app/azora.lock": f'version: 1\npackages: [ {{ name: "words" source: "git" path: "" url: "{URL}" reference: "rev:v2" rev: "0123456789012345678901234567890123456789" }} ]\n'}),
        azora("app", "run"),
    ]
    + repository(
        "engine.git-src",
        {
            "workspace.azon": 'members: ["core", "draw", "leaves"]\n',
            **under("core", library("core", "engine.core", "core", "core")),
            **under("draw", library("draw", "engine.draw", "draw", "draw", 'dependencies: { core: { path: "../core" } }\n')),
            **under("leaves", library("leaves", "engine.leaves", "leaves", "l", 'dependencies: { out: { path: "../../../../../../words.git-src" } }\n')),
        },
    )
    + [
        write(under("game", project("game", f'    draw: {{ git: "file://{ROOT}/engine.git-src/" }}\n', "import std.io\nimport engine.draw\n\nfunc main() { println(draw()) }\n"))),
        azora("game", "run"),
        azora("game", "add", "core", "--git", f"file://{ROOT}/engine.git-src/"),
        azora("game", "add", "leaves", "--git", f"file://{ROOT}/engine.git-src/"),
        azora("game", "build"),
    ],
}


def play(program, steps):
    """Each command's output and status, then the files left behind."""
    shutil.rmtree(ROOT, ignore_errors=True)
    os.makedirs(ROOT)
    observed = []
    for step in steps:
        if step[0] == FILES:
            for path, text in step[1].items():
                target = os.path.join(ROOT, path)
                os.makedirs(os.path.dirname(target), exist_ok=True)
                with open(target, "w", encoding="utf-8") as out:
                    out.write(text)
            continue
        command = [program if step[0] == RUN else GIT, *step[2]]
        done = subprocess.run(command, cwd=os.path.join(ROOT, step[1]), env=ENVIRONMENT, capture_output=True, stdin=subprocess.DEVNULL)
        if step[0] == GITS:
            if done.returncode != 0:
                sys.exit(f"git {' '.join(step[2])}: {done.stderr.decode()}")
            continue
        label = f"({step[1]}) azora {' '.join(step[2])}"
        observed.append((label, {"status": done.returncode, "stdout": done.stdout.decode(), "stderr": done.stderr.decode()}))
    for folder, names, files in os.walk(ROOT):
        # Git's own files hold times; the checkouts beside them are compared.
        names[:] = sorted(n for n in names if n != ".git" and not (n == "db" and folder.endswith("/git")))
        for name in sorted(files):
            path = os.path.join(folder, name)
            with open(path, "rb") as file:
                content = file.read()
            if content[:4] in (b"\xcf\xfa\xed\xfe", b"\x7fELF"):
                content = b"executable"
            observed.append((os.path.relpath(path, ROOT), {"content": content.decode("utf-8", "replace")}))
    return observed


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    reference, program = (os.path.abspath(p) for p in sys.argv[1:3])
    chosen = sys.argv[3:] or list(SCENARIOS)
    checks = differing = 0
    for name in chosen:
        expected = play(reference, SCENARIOS[name])
        actual = play(program, SCENARIOS[name])
        if os.environ.get("SHOW"):
            for label, seen in expected:
                if "status" in seen:
                    print(f"[{name}] {label} -> {seen['status']}: {(seen['stdout'] + seen['stderr']).strip()!r:.260}")
        if [label for label, _ in expected] != [label for label, _ in actual]:
            differing += 1
            missing = {label for label, _ in expected} ^ {label for label, _ in actual}
            print(f"[{name}] files differ: {sorted(missing)}")
        for (label, want), (other, got) in zip(expected, actual):
            checks += 1
            if label == other and want != got:
                differing += 1
                print(f"[{name}] {label}")
                for part in want:
                    if want[part] != got[part]:
                        print(f"  {part}: reference {want[part]!r:.700}\n  {' ' * len(part)}  compared  {got[part]!r:.700}")
    shutil.rmtree(ROOT, ignore_errors=True)
    print(f"{checks} checks, {differing} different")
    sys.exit(1 if differing else 0)


main()
