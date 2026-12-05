#!/usr/bin/env python3
"""Host-side tests; never access hardware. Requires cc and dtc."""
import ctypes as c
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

HERE = Path(__file__).resolve().parent

class Region(c.Structure):
    _fields_ = [('base', c.c_uint64), ('size', c.c_uint64),
                ('count', c.c_uint32), ('present', c.c_uint32)]

class FB(c.Structure):
    _fields_ = [('base', c.c_uint64), ('size', c.c_uint64),
                ('fields', c.c_uint32), ('width', c.c_uint32),
                ('height', c.c_uint32), ('stride', c.c_uint32),
                ('status', c.c_uint32), ('format', c.c_char * 32)]

class Info(c.Structure):
    _fields_ = [('total_size', c.c_uint32), ('memory_found', c.c_uint32),
                ('fb_found', c.c_uint32), ('memory', Region), ('fb', FB)]

class Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        so = Path(cls.tmp.name) / 'diag.so'
        subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror',
                        '-shared', '-fPIC', str(HERE/'fdt_diag.c'), '-o', str(so)], check=True)
        cls.lib = c.CDLL(str(so))
        cls.lib.z9_fdt_parse.argtypes = [c.c_void_p,c.c_size_t,c.POINTER(Info)]
        cls.lib.z9_fdt_parse.restype = c.c_int
        cls.lib.z9_fb_check.argtypes = [c.POINTER(FB)]
        cls.lib.z9_fb_check.restype = c.c_uint32

    @classmethod
    def tearDownClass(cls): cls.tmp.cleanup()

    def parse(self, blob, cap=None):
        buf = c.create_string_buffer(bytes(blob))
        info = Info()
        result = self.lib.z9_fdt_parse(buf, len(blob) if cap is None else cap, c.byref(info))
        return result, info

    def dtb(self, source):
        return subprocess.run(['dtc','-q','-I','dts','-O','dtb'], input=source.encode(),
                              stdout=subprocess.PIPE, check=True).stdout

    # Synthetic addresses and dimensions exercise parsing, not Z9 hardware.
    def fixture(self, ac=2, sc=2, extra='', reg='0 0x40000000 0 0x100000'):
        return self.dtb('''/dts-v1/; / { #address-cells = <%d>; #size-cells = <%d>;
          memory@40000000 { device_type="memory"; reg=<%s>; };
          chosen { #address-cells=<%d>; #size-cells=<%d>; ranges;
            framebuffer@40000000 { compatible="simple-framebuffer"; reg=<%s>;
              width=<320>; height=<360>; stride=<1280>; format="a8r8g8b8"; %s };
          }; };''' % (ac,sc,reg,ac,sc,reg,extra))

    def test_64bit_and_fb(self):
        r,x = self.parse(self.fixture())
        self.assertEqual(r,0); self.assertEqual(x.memory.base,0x40000000)
        self.assertEqual(x.memory.size,0x100000); self.assertEqual(x.memory.count,1)
        self.assertEqual(x.fb.fields,31); self.assertEqual(x.fb.status,0)
        self.assertEqual((x.fb.width,x.fb.height,x.fb.stride),(320,360,1280))
        self.assertEqual(x.fb.format,b'a8r8g8b8')

    def test_32bit_and_disabled(self):
        r,x = self.parse(self.fixture(1,1,'status="disabled";', '0x40000000 0x100000'))
        self.assertEqual(r,0); self.assertEqual(x.fb.status,2); self.assertEqual(x.fb.base,0x40000000)
        self.assertEqual(self.lib.z9_fb_check(c.byref(x.fb)),2)

    def test_fb_sanity(self):
        r,x=self.parse(self.fixture()); self.assertEqual(r,0)
        self.assertEqual(self.lib.z9_fb_check(c.byref(x.fb)),0)
        x.fb.stride=100; self.assertTrue(self.lib.z9_fb_check(c.byref(x.fb)) & 8)
        x.fb.stride=1280; x.fb.size=3; self.assertTrue(self.lib.z9_fb_check(c.byref(x.fb)) & 16)
        x.fb.size=0x100000; x.fb.format=b'unknown'; self.assertTrue(self.lib.z9_fb_check(c.byref(x.fb)) & 4)
        x.fb.fields=0; self.assertTrue(self.lib.z9_fb_check(c.byref(x.fb)) & 1)

    def test_bus_cell_defaults_are_not_inherited(self):
        raw = self.dtb('''/dts-v1/; / { #address-cells=<1>; #size-cells=<1>;
          chosen { framebuffer@40000000 { compatible="simple-framebuffer";
            reg=<0 0x40000000 0x100000>; width=<320>; height=<360>;
            stride=<1280>; format="a8r8g8b8"; }; }; };''')
        result, info = self.parse(raw)
        self.assertEqual(result, 0)
        self.assertEqual((info.fb.base, info.fb.size), (0x40000000, 0x100000))

    def test_overflow_region(self):
        r,_ = self.parse(self.fixture(reg='0xffffffff 0xfffffff0 0 0x100'))
        self.assertEqual(r,-4)

    def test_bad_lengths_and_offsets(self):
        raw=self.fixture()
        for cap in (0, 39, 40, len(raw)-1): self.assertNotEqual(self.parse(raw,cap)[0],0)
        for offset, value in ((0,0), (4,len(raw)+1), (8,len(raw)), (12,len(raw)), (32,0xffffffff), (36,0xffffffff)):
            bad=bytearray(raw); struct.pack_into('>I',bad,offset,value)
            self.assertNotEqual(self.parse(bad)[0],0,offset)

    def test_bad_compatible_and_format(self):
        raw=self.fixture()
        for s in (b'simple-framebuffer\0',b'a8r8g8b8\0'):
            bad=bytearray(raw); p=bad.index(s); bad[p+len(s)-1]=65
            self.assertNotEqual(self.parse(bad)[0],0)

    @unittest.skipUnless(os.environ.get("Z9_STOCK_DTB") and os.environ.get("Z9_MERGED_DTB"), "optional local stock fixtures not provided")
    def test_no_fb_and_real_stock(self):
        stock=Path(os.environ['Z9_STOCK_DTB']).read_bytes()
        for raw in (stock,Path(os.environ['Z9_MERGED_DTB']).read_bytes()):
            r,x=self.parse(raw)
            self.assertEqual(r,0); self.assertEqual(x.fb_found,0)
            self.assertEqual(x.memory_found,1)
            self.assertEqual((x.memory.base,x.memory.size),(0,0))

if __name__=='__main__': unittest.main(verbosity=2)
