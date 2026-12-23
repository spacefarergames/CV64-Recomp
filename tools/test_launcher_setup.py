"""End-to-end CLI import checks. Supply your own supported ROM; none is included."""
import argparse
import array
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
import zipfile

EXE = None
ROM = None
BUILD = None


class LauncherSetupTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix='launcher-setup-',dir=BUILD)
        self.root=Path(self.temporary.name).resolve()
        assert self.root.is_relative_to(BUILD.resolve())
        self.addCleanup(self.temporary.cleanup)
        self.data=self.root/'managed data';self.caller=self.root/'unrelated caller';self.caller.mkdir()

    def run_game(self,*args):
        return subprocess.run([str(EXE),*map(str,args)],cwd=self.caller,
            env={**os.environ,'RECOMPLAUNCHER':'1','RECOMPLAUNCHER_DATA':str(self.data)},
            capture_output=True,text=True,encoding='utf-8',errors='replace',timeout=15)

    def check_ready(self):
        self.assertEqual((self.data/'cv64.us.1.0.z64').read_bytes(),ROM)
        self.assertEqual(json.loads((self.data/'setup/rom-ready.json').read_text())['game'],'cv64.us.1.0')
        self.assertEqual(list(self.caller.iterdir()),[])
        self.assertFalse((self.data/'graphics.json').exists())

    def test_all_byte_orders_plain_and_zipped_with_unicode_paths(self):
        versions={'z64':ROM}
        for extension,size in [('v64','H'),('n64','I')]:
            swapped=array.array(size);swapped.frombytes(ROM);swapped.byteswap();versions[extension]=swapped.tobytes()
        for extension,content in versions.items():
            for zipped in [False,True]:
                with self.subTest(extension=extension,zipped=zipped):
                    path=self.root/('copy-\u00e9-\u4e2d\u6587 '+extension+('.zip' if zipped else '.'+extension))
                    if zipped:
                        with zipfile.ZipFile(path,'w',zipfile.ZIP_DEFLATED) as z:
                            z.writestr('folder/GAME.'+extension.upper(),content);z.writestr('notes.txt','A backup of my own game')
                    else:path.write_bytes(content)
                    result=self.run_game('--prepare','--game='+str(path))
                    self.assertEqual(result.returncode,0,result.stdout+result.stderr)
                    self.assertIn('progress 1',result.stdout);self.check_ready()

    def test_existing_copy_reused_after_original_is_removed(self):
        source=self.root/'my-copy.z64';source.write_bytes(ROM)
        self.assertEqual(self.run_game('--prepare','--game',source).returncode,0)
        source.unlink()
        result=self.run_game('--prepare')
        self.assertEqual(result.returncode,0,result.stderr)
        self.assertIn('progress 1 Already built',result.stdout);self.check_ready()

    def test_wrong_short_and_missing_inputs_fail_without_a_window(self):
        for index,content in enumerate([b'not a game',b'\x80\x37\x12\x40',bytes(128)]):
            path=self.root/(str(index)+'.z64');path.write_bytes(content)
            result=self.run_game('--prepare','--game='+str(path))
            self.assertEqual(result.returncode,2)
            self.assertIn('wrong-input game',result.stdout)
            self.assertFalse((self.data/'setup/rom-ready.json').exists())
        self.assertEqual(self.run_game('--prepare','--game='+str(self.root/'missing.z64')).returncode,2)
        self.assertEqual(self.run_game('--prepare').returncode,2)

    def test_interrupted_setup_is_repaired(self):
        (self.data/'setup').mkdir(parents=True)
        (self.data/'setup/rom-ready.tmp').write_text('interrupted')
        (self.data/'cv64.us.1.0.z64').write_bytes(ROM[:1024])
        source=self.root/'game.z64';source.write_bytes(ROM)
        result=self.run_game('--prepare','--game='+str(source))
        self.assertEqual(result.returncode,0,result.stderr);self.check_ready()
        self.assertFalse((self.data/'setup/rom-ready.tmp').exists())

    def test_zip_entries_are_not_extracted_to_their_named_paths(self):
        path=self.root/'archive.zip'
        with zipfile.ZipFile(path,'w') as z:z.writestr('../outside.z64',ROM)
        result=self.run_game('--prepare','--game='+str(path))
        self.assertEqual(result.returncode,0,result.stderr);self.check_ready()
        self.assertFalse((self.root/'outside.z64').exists())


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe',type=Path,required=True)
    parser.add_argument('--rom',type=Path,required=True)
    args=parser.parse_args();EXE=args.exe.resolve();ROM=args.rom.read_bytes()
    BUILD=Path(__file__).resolve().parent.parent/'build';BUILD.mkdir(exist_ok=True)
    unittest.main(argv=['test_launcher_setup'])
