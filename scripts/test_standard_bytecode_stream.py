import unittest
from fix_standard_bytecode_stream import patch

class TestPatch(unittest.TestCase):
    def test_pinned_source(self):
        from pathlib import Path
        import os
        source = (Path(os.environ["KRKR_ROOT"]) / "cpp/core/tjs2/tjs.cpp").read_text()
        out = patch(source)
        start = out.index("bool tTJS::LoadByteCode(class tTJSBinaryStream")
        end = out.index("bool tTJS::LoadBinaryDictionayArray", start)
        block = out[start:end]
        self.assertEqual(block.count("stream->ReadBuffer("), 2)
        self.assertLess(block.index("numeric_limits<tjs_uint>"), block.index("new tjs_uint8"))
        self.assertIn("IsTJS2ByteCode(header)", block)
        self.assertEqual(out[end:], source[source.index("bool tTJS::LoadBinaryDictionayArray"):])
        with self.assertRaises(ValueError):
            patch(source.replace("stream->Read(buff, static_cast<tjs_uint>(streamlen));", "", 1))

if __name__ == "__main__":
    unittest.main()
