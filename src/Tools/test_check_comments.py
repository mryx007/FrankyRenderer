"""Comment blocks are measured per run of full-line comments."""
import unittest

import check_comments as c

ALL = set(range(1, 100))
EIGHT = "".join(f"// {i}\n" for i in range(1, 9))
NINE = EIGHT + "// 9\n"


class CommentCheckTest(unittest.TestCase):
    def test_cpp(self):
        self.assertEqual(c.problems("int a;\n" + EIGHT + "int b;\n", ".cpp", ALL), [])
        self.assertEqual(c.problems("int a;\n" + NINE + "int b;\n", ".cpp", ALL), [(2, 9)])
        block = "/* 1\n" + "".join(f" {i}\n" for i in range(2, 9)) + " 9 */\nint b;\n"
        self.assertEqual(c.problems(block, ".h", ALL), [(1, 9)])
        trailing = "".join(f"int a{i}; // {i}\n" for i in range(12))
        self.assertEqual(c.problems(trailing, ".cpp", ALL), [])

    def test_only_changed_lines(self):
        self.assertEqual(c.problems(NINE + "int b;\n", ".cpp", {10}), [])
        self.assertEqual(c.problems(NINE + "int b;\n", ".cpp", {3}), [(1, 9)])

    def test_marker(self):
        self.assertEqual(c.problems("// comment-ok\n" + EIGHT, ".cpp", ALL), [])

    def test_licence(self):
        notice = "/*\n * (C) 2018 see Authors.txt\n" + "".join(f" * {i}\n" for i in range(9)) + " */\n"
        self.assertEqual(c.problems(notice, ".h", ALL), [])

    def test_python_and_yaml(self):
        doc = 'def f():\n    """1\n' + "".join(f"    {i}\n" for i in range(2, 9)) + '    9"""\n    return 1\n'
        self.assertEqual(c.problems(doc, ".py", ALL), [(2, 9)])
        self.assertEqual(c.problems('def f():\n    """One line."""\n', ".py", ALL), [])
        self.assertEqual(c.problems("#!/usr/bin/env python\nx = 1\n", ".py", ALL), [])
        text = 'x = f"""\n1\n"""\n' + "".join(f"y{i} = 1\n" for i in range(12)) + '"""Doc."""\n'
        self.assertEqual(c.problems(text, ".py", ALL), [])
        yaml = "on:\n" + "".join(f"# {i}\n" for i in range(1, 10)) + "jobs:\n"
        self.assertEqual(c.problems(yaml, ".yml", ALL), [(2, 9)])


if __name__ == "__main__":
    unittest.main()
