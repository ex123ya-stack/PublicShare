from pathlib import Path
import tempfile
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from generate import Registry, render


class TestRegistry(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name) / "system.prl"
        self.other = self.root.with_name("other.prl")
        self.reg = Registry()

    def parse(self, text):
        self.root.write_text(text)
        self.reg.visit(self.root)
        return self.reg.params

    def test_cycle(self):
        self.other.write_text('IMPORT("system.prl")')
        with self.assertRaisesRegex(ValueError, 'cycle'):
            self.parse('IMPORT("other.prl")')

    def test_order(self):
        self.other.write_text('REG_PARAM(B,int,0,1)')
        params = self.parse('REG_PARAM(A,int,0,0) IMPORT("other.prl") '
                            'IMPORT("./other.prl") REG_PARAM(C,int,0,2)')
        self.assertEqual(list(params), ['A', 'B', 'C'])

    def test_literals(self):
        params = self.parse(r'''REG_PARAM(X,T,F(1,2),{
            .s="a,)//\"\\", /* } */ .x=F(1,2), .c=','})''')
        self.assertIn(r'"a,)//\"\\"', params['X'][3])
        self.assertIn("F(1,2)", params['X'][3])
        self.assertEqual(params['X'][2], "F(1,2)")

    def test_splice(self):
        params = self.parse('REG_PA\\\nRAM(X,int,0,1/**/+2) // ignored\\\nBAD()')
        self.assertEqual(params['X'][3], "1 +2")

    def test_no_expansion(self):
        self.assertEqual(self.parse('REG_PARAM(X,int,0,__LINE__)')['X'][3], '__LINE__')

    def test_headers(self):
        self.root.with_name("some.h").touch()
        self.parse('DEPENDS("some.h") REG_PARAM(X,int,0,VALUE)')
        files = dict(render(self.reg, self.root.parent))
        self.assertIn('some.h', files['prl-param-defaults.h'])
        self.assertNotIn('some.h', files['prl-param-types.h'])
        self.assertIn('PRL_PARAM_ID_OF_X = 0', files['prl-param-ids.h'])

    def test_nested(self):
        params = self.parse('''/** doc */
            REG_PARAM(CFG, CONFIG_T, FLAGS(A, B), {
                .p = (P){.x = F(1,2), .y = 3},
                .a = {[1] = 4, [2] = 5,}, // ] } ,
                .n = sizeof(int[2][3]),
            }); REG_PARAM(OK, int, 0, (1, 2))''')
        self.assertIn('F(1,2)', params['CFG'][3])
        self.assertEqual(params['OK'][3], '(1, 2)')

    def test_escapes(self):
        value = r'''{u8"// , ) /*" "\x4A\012\u0410", L'\'', '\\', u"  ", U'('}'''
        self.assertEqual(self.parse(f'REG_PARAM(X,T,0,{value})')['X'][3], value)

    def test_comments(self):
        text = 'REG_PARAM/**/(X, unsigned/**/int, 0, 1 +/**/+ 2)'
        self.assertEqual(self.parse(text)['X'][1:], ('unsigned int', '0', '1 + + 2'))

    def test_crlf_and_bom(self):
        self.root.write_bytes(b'\xef\xbb\xbfREG_PARAM(X,T,0,"a\\\r\nb")\r\n')
        self.reg.visit(self.root)
        self.assertEqual(self.reg.params['X'][3], '"ab"')

    def test_c17_spelling(self):
        value = self.parse('REG_PA??/\nRAM(X,T,0,<% <:1:> = 1, 2 %>)')['X'][3]
        self.assertEqual(value, '<% <:1:> = 1, 2 %>')

    def test_line_number(self):
        with self.assertRaisesRegex(ValueError, 'system.prl:4:'):
            self.parse('REG_PA\\\nRAM(X,T,0,1)\n/* x\n */ BAD()')

    def test_bad_lexemes(self):
        for arg in ['"bad', "'bad", '"line\nbreak"', '{1,2', 'f(2]', '0,1',
                    '[2}', '/*', '#if 1', '']:
            with self.subTest(arg=arg), self.assertRaises(ValueError):
                self.root.write_text(f'REG_PARAM(X,T,0,{arg})')
                Registry().visit(self.root)

    def test_invalid(self):
        for text in ['REG_PARAM(A,int,0,1)' * 2, 'REG_PARAM(X,T,0,F(1,2)',
                     'REG_PARAM(X,int,0)', 'INVALID()', '/*', 'REG_PARAM(X,T,,0)',
                     'DEPENDS("other.prl")', 'REG_ARRAY(X,T,5,{0})',
                     'REG_CONST(X,T,0)', 'REG_PARAM(12,int,0,0)']:
            with self.subTest(text=text), self.assertRaises(ValueError):
                self.root.write_text(text)
                Registry().visit(self.root)


if __name__ == '__main__':
    unittest.main()
