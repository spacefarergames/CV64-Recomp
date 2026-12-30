"""Run with: python -m unittest discover -s tools -p test_hd_textures.py"""
import json
import os
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch
import zipfile
import zlib

from hd_textures import classify_material, Worker, decode_tmem, decode_framebuffer, write_png, read_png_rgba, preserve_alpha, raw_view_hash


def png(width, height):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress((b"\0" + b"\xff" * width * 4) * height)) + chunk(b"IEND", b""))


class DecoderTests(unittest.TestCase):
    def info(self, fmt, size, width=2, height=1, tlut="None"):
        return {"width": width, "height": height, "tlut": tlut,
                "tile": {"fmt": fmt, "siz": size, "line": 1, "tmem": 0, "palette": 0}}

    def test_intensity_alpha_and_odd_row_swizzle(self):
        data = bytearray(4096)
        data[0], data[12] = 0xF0, 0x8F
        width, height, pixels = decode_tmem(data, self.info(4, 0, height=2))
        self.assertEqual((width, height), (2, 2))
        self.assertEqual(pixels, bytes([255] * 4 + [0] * 4 + [136] * 4 + [255] * 4))

    def test_ci4_rgba16_palette(self):
        data = bytearray(4096)
        data[0] = 0x12
        data[2056:2058] = b"\xf8\x01"
        data[2064:2066] = b"\x07\xc1"
        self.assertEqual(decode_tmem(data, self.info(2, 0, tlut="RGBA16"))[2],
                         bytes([255, 0, 0, 255, 0, 255, 0, 255]))

    def test_rgba32_split_tmem(self):
        data = bytearray(4096)
        data[0:2], data[2048:2050] = b"\x01\x02", b"\x03\x04"
        self.assertEqual(decode_tmem(data, self.info(0, 3, width=1))[2], b"\x01\x02\x03\x04")

    def test_raw_view_decodes_wrapped_pixels_with_context_specific_identity(self):
        info=self.info(2,0,width=257,height=17,tlut="RGBA16")
        info["tile"].update(line=16,palette=1,cms=2,cmt=2,lrs=1024,lrt=64)
        data=bytearray(4096);data[0]=0x10;data[2048+17*8:2050+17*8]=b"\xf8\x01"
        with self.assertRaises(ValueError):decode_tmem(data,info)
        view={**info,"rawTMEMView":True}
        w,h,pixels=decode_tmem(data,view)
        self.assertEqual(pixels[:4],bytes([255,0,0,255]))
        self.assertEqual(pixels[16*w*4:16*w*4+4],pixels[:4])
        self.assertEqual(raw_view_hash(0x005d382e2a757131,info),"151f6ba86c4d994a")
        other={**info,"tile":{**info["tile"],"palette":2}}
        self.assertNotEqual(raw_view_hash(0x005d382e2a757131,info),raw_view_hash(0x005d382e2a757131,other))

    def test_incomplete_memory_rejected(self):
        with self.assertRaises(ValueError):
            decode_tmem(bytes(10), self.info(4, 0))


class CPUFramebufferTests(unittest.TestCase):
    def test_rgba16_word_swapping_and_opaque_vi_alpha(self):
        info = {"width": 2, "height": 1, "size": 2}
        self.assertEqual(decode_framebuffer(bytes([0xC0, 0x07, 0x01, 0xF8]), info)[2], bytes([255, 0, 0, 255, 0, 255, 0, 255]))

    def test_rgba32_word_swapping(self):
        self.assertEqual(decode_framebuffer(bytes([4, 3, 2, 1]), {"width": 1, "height": 1, "size": 3})[2], bytes([1, 2, 3, 255]))

    def test_incomplete_screen_rejected(self):
        with self.assertRaises(ValueError):
            decode_framebuffer(bytes(2), {"width": 320, "height": 240, "size": 2})


class AlphaTests(unittest.TestCase):
    def test_noninteger_dimensions_preserve_native_cutouts_and_hud_coverage(self):
        with tempfile.TemporaryDirectory() as folder:
            source,output=Path(folder)/'source.png',Path(folder)/'out.png'
            write_png(source,2,1,bytes([255,200,80,255,0,0,0,0]))
            for smooth,expected in [(False,[255,255,0,0,0]),(True,[255,230,128,26,0])]:
                write_png(output,5,3,bytes([80,90,100,17])*15)
                preserve_alpha(source,output,smooth=smooth,scale=None)
                width,height,pixels=read_png_rgba(output)
                self.assertEqual((width,height),(5,3))
                self.assertEqual(list(pixels[3::4]),expected*3)

    def test_source_coverage_replaces_ai_alpha(self):
        with tempfile.TemporaryDirectory() as folder:
            source, output = Path(folder)/"source.png", Path(folder)/"out.png"
            write_png(source, 3, 1, bytes([10,20,30,0, 10,20,30,128, 10,20,30,255]))
            write_png(output, 12, 4, bytes([50,60,70,17])*48)
            preserve_alpha(source, output)
            _, _, rgba = read_png_rgba(output)
            self.assertEqual(list(rgba[3::4]), ([0]*4+[128]*4+[255]*4)*4)
            self.assertEqual(rgba[:3], bytes([50,60,70]))


class PipelineTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name) / "hd"
        self.root.mkdir()
        self.binary = self.root / "upscayl.exe"
        self.binary.write_bytes(b"test-backend")
        for ext in ("bin", "param"):
            (self.root / f"test.{ext}").write_bytes(b"test-model")
        self.worker = Worker(self.root, self.binary, self.root, "test")
        self.source = self.worker.dump / "0123456789abcdef.v5.png"
        self.source.write_bytes(png(2, 3))

    def upscale(self, command, **kwargs):
        output = Path(command[command.index("-o") + 1])
        for source in Path(command[command.index("-i") + 1]).glob("*.png"):
            from hd_textures import png_size
            width,height=png_size(source)
            (output / source.name).write_bytes(png(width*4,height*4))
        return type("Result", (), {"returncode": 0})()

    def test_bundled_texture_is_not_upscaled_again_but_missing_texture_is(self):
        known='0123456789abcdef';missing='fedcba9876543210'
        self.worker.baseline_hashes={known}
        (self.worker.dump/(missing+'.v5.png')).write_bytes(png(2,3))
        with patch('hd_textures.subprocess.run',side_effect=self.upscale):self.worker.scan(force=True)
        self.assertNotIn(known,self.worker.state)
        self.assertIn(missing,self.worker.state)

    def test_managed_cache_reads_the_explicit_graphics_settings(self):
        settings=self.root/'managed-graphics.json'
        settings.write_text(json.dumps({'hd_upscale_budget':'AfterPlay'}))
        self.worker.settings_path=settings
        self.assertEqual(self.worker.settings()['hd_upscale_budget'],'AfterPlay')
        self.worker.playing=True
        with patch('hd_textures.subprocess.run') as gpu:self.worker.scan();gpu.assert_not_called()

    def test_seeded_materials_survive_the_first_new_capture(self):
        seeded='aaaaaaaaaaaaaaaa'
        (self.root/'materials.json').write_text(json.dumps({seeded:'grass'}))
        worker=Worker(self.root,self.binary,self.root,'test')
        with patch('hd_textures.subprocess.run',side_effect=self.upscale):worker.scan(force=True)
        materials=json.loads((self.root/'materials.json').read_text())
        self.assertEqual(materials[seeded],'grass')
        self.assertIn('0123456789abcdef',materials)

    def test_seeded_capture_does_not_decode_the_whole_material_library(self):
        key='0123456789abcdef'
        self.worker.materials[key]='turf';self.worker.baseline_hashes={key}
        with patch('hd_textures.read_png_rgba',side_effect=AssertionError('Seed was decoded')):
            self.worker.scan(force=True)
        self.assertEqual(self.worker.materials[key],'turf')

    def test_background_material_classification_has_a_bounded_batch(self):
        keys={f'{i:016x}' for i in range(20)}|{'0123456789abcdef'}
        for key in keys:(self.worker.dump/(key+'.v5.png')).write_bytes(png(2,3))
        self.worker.baseline_hashes=keys;self.worker.playing=True
        (self.root.parent/"graphics.json").write_text(json.dumps({"hd_upscale_budget":"Background"}))
        self.worker.performance=lambda:{"gameplay":False}
        self.worker.scan(force=True)
        self.assertEqual(len(self.worker.materials),16)
        self.worker.scan(force=True)
        self.assertEqual(len(self.worker.materials),21)

    def test_busy_material_publication_is_retried_without_losing_hints(self):
        from hd_textures import atomic_json
        self.worker.baseline_hashes={'0123456789abcdef'}
        def busy(path,value):
            if path.name=='materials.json':raise PermissionError('busy')
            return atomic_json(path,value)
        with patch('hd_textures.atomic_json',side_effect=busy):self.worker.scan(force=True)
        self.assertTrue(self.worker.material_dirty)
        self.worker.scan(force=True)
        self.assertFalse(self.worker.material_dirty)
        self.assertIn('0123456789abcdef',json.loads((self.root/'materials.json').read_text()))

    def test_refined_pack_coverage_refresh_keeps_detail_and_source(self):
        key="0123456789abcdef"
        (self.worker.dump/(key+".v5.hud.json")).write_text('{}')
        with patch("hd_textures.subprocess.run",side_effect=self.upscale):self.worker.scan(force=True)
        first_path=self.worker.state[key]["path"]
        first_bytes=(self.worker.pack/first_path).read_bytes()
        refined="textures/"+key+".lite-pass2.png"
        (self.worker.pack/refined).write_bytes(png(32,48))
        self.worker.state[key].update(path=refined,detailPass=2,alphaPolicy=1,refinementSource=first_path)
        with patch("hd_textures.subprocess.run") as gpu:
            self.assertTrue(self.worker.scan(force=True));gpu.assert_not_called()
        state=self.worker.state[key]
        self.assertEqual(state["detailPass"],2)
        self.assertEqual(state["refinementSource"],first_path)
        self.assertIn(".detail2.hud2.png",state["path"])
        self.assertEqual(read_png_rgba(self.worker.pack/state["path"])[:2],(32,48))
        self.assertEqual((self.worker.pack/first_path).read_bytes(),first_bytes)

    def test_reduced_pack_hud_refresh_keeps_fractional_size_and_refinement(self):
        key='0123456789abcdef'
        with patch('hd_textures.subprocess.run',side_effect=self.upscale):self.worker.scan(force=True)
        original=self.worker.state[key]['path'];reduced='textures/'+key+'.size70.png'
        write_png(self.worker.pack/reduced,22,34,bytes([40,50,60,0])*(22*34))
        self.worker.state[key].update(path=reduced,detailPass=2,resolutionScale=.7,refinementSource=original,alphaPolicy=1)
        (self.worker.dump/(key+'.v5.hud.json')).write_text('{}')
        with patch('hd_textures.subprocess.run') as gpu:self.worker.scan(force=True);gpu.assert_not_called()
        entry=self.worker.state[key];width,height,pixels=read_png_rgba(self.worker.pack/entry['path'])
        self.assertEqual((width,height),(22,34));self.assertEqual(entry['resolutionScale'],.7)
        self.assertEqual(entry['detailPass'],2);self.assertIn('.size70.hud2.png',entry['path'])
        self.assertTrue(all(value==255 for value in pixels[3::4]))

    def test_pending_raw_dump_migrates_to_view_key_without_unsafe_legacy_mapping(self):
        legacy="005d382e2a757131"
        info={"width":257,"height":17,"is2D":True,"tlut":"RGBA16","tile":{"fmt":2,"siz":0,"line":16,"tmem":0,"palette":1,"cms":2,"cmt":2,"lrs":1024,"lrt":64}}
        metadata=self.worker.dump/(legacy+".v5.tile.json");metadata.write_text(json.dumps(info));original=metadata.read_bytes()
        (self.worker.dump/(legacy+".v5.tmem")).write_bytes(bytes(4096))
        with patch("hd_textures.subprocess.run",side_effect=self.upscale):self.worker.scan(force=True)
        key=raw_view_hash(int(legacy,16),info)
        self.assertNotIn(legacy,self.worker.state)
        self.assertIn(key,self.worker.state)
        self.assertEqual(self.worker.raw_aliases[legacy],key)
        self.assertEqual(self.worker.state[key]["alphaPolicy"],2)
        self.assertEqual(metadata.read_bytes(),original)
        with patch("hd_textures.subprocess.run") as gpu:self.assertFalse(self.worker.scan(force=True));gpu.assert_not_called()

    def test_legacy_output_is_repaired_without_gpu(self):
        with patch("hd_textures.subprocess.run", side_effect=self.upscale):
            self.worker.scan(force=True)
        key = "0123456789abcdef"
        original_path = self.worker.state[key]["path"]
        del self.worker.state[key]["alphaPolicy"]
        legacy_path = original_path.replace(".alpha1", "")
        (self.worker.pack/original_path).rename(self.worker.pack/legacy_path)
        self.worker.state[key]["path"] = legacy_path
        with patch("hd_textures.subprocess.run") as gpu:
            self.worker.scan(force=True)
            gpu.assert_not_called()
        self.assertEqual(self.worker.state[key]["alphaPolicy"], 1)
        self.assertNotEqual(self.worker.state[key]["path"], legacy_path)

    def test_hud_refresh_preserves_world_assets_and_updates_coverage(self):
        with patch("hd_textures.subprocess.run", side_effect=self.upscale):self.worker.scan(force=True)
        key="0123456789abcdef"
        (self.worker.dump/(key+".v5.hud.json")).write_text('{}')
        untouched=self.worker.dump/"fedcba9876543210.v5.png";untouched.write_bytes(png(3,3))
        self.worker.hud_only=True
        with patch("hd_textures.subprocess.run") as gpu:self.worker.scan(force=True);gpu.assert_not_called()
        self.assertEqual(self.worker.state[key]["alphaPolicy"],2)
        self.assertTrue(self.worker.state[key]["path"].endswith('.hud2.png'))
        self.assertNotIn("fedcba9876543210",self.worker.state)

    def test_incremental_and_archive(self):
        with patch("hd_textures.subprocess.run", side_effect=self.upscale) as gpu:
            self.assertTrue(self.worker.scan(force=True))
            self.assertFalse(self.worker.scan(force=True))
            self.assertEqual(gpu.call_count, 1)
        self.worker.bundle()
        with zipfile.ZipFile(self.root / "Castlevania64-HD.rtz") as archive:
            db = json.loads(archive.read("rt64.json"))
            self.assertEqual(db["configuration"]["hashVersion"], 5)
            self.assertEqual(db["textures"][0]["hashes"]["rt64"], "0123456789abcdef")
            self.assertIn(db["textures"][0]["path"], archive.namelist())
            self.assertTrue(all(item.compress_type == zipfile.ZIP_DEFLATED for item in archive.infolist()))
            self.assertEqual(archive.read(db["textures"][0]["path"]), (self.worker.pack / db["textures"][0]["path"]).read_bytes())

    def test_hud_migration_publishes_one_batch_and_retries_a_busy_reader(self):
        other=self.worker.dump/"fedcba9876543210.v5.png";other.write_bytes(png(3,3))
        with patch("hd_textures.subprocess.run",side_effect=self.upscale):self.worker.scan(force=True)
        for key in self.worker.state:(self.worker.dump/(key+".v5.hud.json")).write_text('{}')
        with patch.object(self.worker,"publish",side_effect=PermissionError("busy")) as publish,patch("hd_textures.subprocess.run") as gpu:
            self.assertTrue(self.worker.scan(force=True));self.assertEqual(publish.call_count,1);gpu.assert_not_called()
        self.assertTrue(self.worker.dirty)
        with patch.object(self.worker,"publish",wraps=self.worker.publish) as publish:
            self.worker.scan(force=True);self.assertEqual(publish.call_count,1)
        self.assertFalse(self.worker.dirty)
        self.assertTrue(all(v["alphaPolicy"]==2 for v in self.worker.state.values()))

    def test_failure_keeps_previous_pack(self):
        with patch("hd_textures.subprocess.run", side_effect=self.upscale):
            self.worker.scan(force=True)
        before = (self.worker.pack / "rt64.json").read_bytes()
        self.source.write_bytes(png(3, 3))
        with patch("hd_textures.subprocess.run", return_value=type("Result", (), {"returncode": 1})()):
            self.assertFalse(self.worker.scan(force=True))
        self.assertEqual(before, (self.worker.pack / "rt64.json").read_bytes())

    def test_incomplete_and_unsupported_dump_skipped(self):
        self.source.write_bytes(png(2, 3)[:-5])
        (self.worker.dump / "fedcba9876543210.v4.png").write_bytes(png(2, 3))
        with patch("hd_textures.subprocess.run") as gpu:
            self.assertFalse(self.worker.scan(force=True))
            gpu.assert_not_called()

    def test_changed_model_reprocessed(self):
        with patch("hd_textures.subprocess.run", side_effect=self.upscale):
            self.worker.scan(force=True)
        (self.root / "test.bin").write_bytes(b"new model")
        updated = Worker(self.root, self.binary, self.root, "test")
        with patch("hd_textures.subprocess.run", side_effect=self.upscale) as gpu:
            self.assertTrue(updated.scan(force=True))
            gpu.assert_called_once()

    def test_after_play_does_not_start_gpu_while_game_runs(self):
        (self.root.parent / "graphics.json").write_text(json.dumps({"hd_upscale_budget": "AfterPlay"}))
        self.worker.playing = True
        with patch("hd_textures.subprocess.run") as gpu:
            self.assertFalse(self.worker.scan())
            gpu.assert_not_called()

    def test_fast_defers_gpu_until_game_closes(self):
        self.worker.playing=True
        with patch.object(self.worker,"budget",return_value=2), patch("hd_textures.subprocess.run") as gpu:
            self.assertFalse(self.worker.scan(force=True));gpu.assert_not_called()

    def test_background_pauses_without_live_telemetry(self):
        self.worker.playing=True
        with patch.object(self.worker,"budget",return_value=1), patch.object(self.worker,"performance",return_value={}), patch("hd_textures.subprocess.run") as gpu:
            self.assertFalse(self.worker.scan(force=True));gpu.assert_not_called()

    def test_background_pauses_during_gameplay(self):
        self.worker.playing=True
        with patch.object(self.worker,"budget",return_value=1), patch.object(self.worker,"performance",return_value={"gameplay":True}), patch("hd_textures.subprocess.run") as gpu:
            self.assertFalse(self.worker.scan(force=True));gpu.assert_not_called()

    def test_background_uses_small_batches(self):
        self.worker.playing = True
        for key in ("1111111111111111", "2222222222222222"):
            (self.worker.dump / (key + ".v5.png")).write_bytes(png(2, 3))
        with patch.object(self.worker, "performance", return_value={"gameplay":False}), patch.object(self.worker, "budget", return_value=1), patch("hd_textures.time.sleep"), patch("hd_textures.subprocess.run", side_effect=self.upscale) as gpu:
            self.assertTrue(self.worker.scan(force=True))
            self.assertEqual(gpu.call_count, 3)
        self.assertEqual(len(self.worker.state), 3)

    def test_after_play_is_default(self):
        self.assertEqual(self.worker.budget(), 0)

    def test_cpu_screen_enters_the_upscale_and_pack_pipeline(self):
        self.source.unlink()
        base = "1111111111111111.v5"
        (self.worker.dump / (base + ".frame.rdram")).write_bytes(bytes(12))
        (self.worker.dump / (base + ".frame.json")).write_text(json.dumps({"width": 2, "height": 3, "size": 2}))
        with patch("hd_textures.subprocess.run", side_effect=self.upscale):
            self.assertTrue(self.worker.scan(force=True))
        self.assertTrue((self.worker.dump / (base + ".png")).is_file())
        self.assertIn("1111111111111111", self.worker.state)

    def test_budget_setting_names_and_values(self):
        settings = self.root.parent / "graphics.json"
        for value, expected in [("AfterPlay", 0), ("Background", 1), ("Fast", 2), (1, 1)]:
            settings.write_text(json.dumps({"hd_upscale_budget": value}))
            self.assertEqual(self.worker.budget(), expected)

    def test_quick_restart_pauses_previous_sessions_gpu_queue(self):
        (self.root.parent / "graphics.json").write_text(json.dumps({"hd_upscale_budget": "AfterPlay"}))
        marker = self.root / f"session-{os.getpid()}.pid"
        marker.write_text(str(os.getpid()))
        with patch("hd_textures.subprocess.run") as gpu:
            self.assertFalse(self.worker.scan(force=True))
            gpu.assert_not_called()
        marker.unlink()
        with patch("hd_textures.subprocess.run", side_effect=self.upscale):
            self.assertTrue(self.worker.scan(force=True))


    def test_background_yields_under_render_pressure(self):
        self.worker.playing=True
        with patch.object(self.worker,"budget",return_value=1), patch.object(self.worker,"performance",return_value={"cooldown_ms":3000,"gameplay":False}), patch("hd_textures.subprocess.run") as gpu:
            self.assertFalse(self.worker.scan(force=True))
            gpu.assert_not_called()

    def test_background_resumes_when_pressure_clears(self):
        self.worker.playing=True
        with patch.object(self.worker,"budget",return_value=1), patch.object(self.worker,"performance",return_value={"cooldown_ms":0,"gameplay":False}), patch("hd_textures.time.sleep"), patch("hd_textures.subprocess.run",side_effect=self.upscale) as gpu:
            self.assertTrue(self.worker.scan(force=True))
            gpu.assert_called_once()

    def test_large_images_deferred_during_gameplay(self):
        self.worker.playing=True
        self.source.write_bytes(png(256,128))
        with patch.object(self.worker,"performance",return_value={"gameplay":True,"cooldown_ms":0}), patch("hd_textures.subprocess.run") as gpu:
            self.assertFalse(self.worker.scan(force=True));gpu.assert_not_called()
        self.worker.playing=False
        with patch("hd_textures.subprocess.run",side_effect=self.upscale) as gpu:
            self.assertTrue(self.worker.scan(force=True));gpu.assert_called_once()

    def test_stale_pressure_does_not_block_worker(self):
        (self.root / "performance.json").write_text(json.dumps({"updated_ms":0,"cooldown_ms":999999}))
        self.worker.playing=True
        self.assertFalse(self.worker.background_paused())

    def test_unchanged_sources_are_not_reread(self):
        with patch("hd_textures.subprocess.run",side_effect=self.upscale):
            self.assertTrue(self.worker.scan(force=True))
        with patch("hd_textures.png_size",side_effect=AssertionError("Unchanged PNG reread")), patch("hd_textures.subprocess.run") as gpu:
            self.assertFalse(self.worker.scan(force=True));gpu.assert_not_called()


class MaterialClassificationTests(unittest.TestCase):
    def test_green_texture_first_seen_in_2d_can_be_world_turf(self):
        pixels=bytes([40,100,30,255])*32*32
        self.assertEqual(classify_material(32,32,pixels),"turf")
        self.assertEqual(classify_material(8,8,pixels[:8*8*4]),"none")
    def test_native_turf_and_alpha_foliage_are_distinguished(self):
        pixels=bytes([40,100,30,255])*32*32
        self.assertEqual(classify_material(32,32,pixels),"turf")
        pixels=bytes([40,100,30,255])*512+bytes([0,0,0,0])*512
        self.assertEqual(classify_material(32,32,pixels),"leaves")
    def test_sparse_green_glyphs_are_not_foliage(self):
        pixels=bytes([40,190,20,255])*96+bytes([0,0,0,0])*(1024-96)
        self.assertEqual(classify_material(32,32,pixels),"none")
    def test_dark_green_and_mixed_grass_edges_are_detected(self):
        self.assertEqual(classify_material(32,32,bytes([12,23,8,255])*1024),'turf')
        mixed=bytes([35,90,20,255])*480+bytes([100,65,30,255])*544
        self.assertEqual(classify_material(32,32,mixed),'turf')

    def test_gray_stone_is_not_turf(self):
        self.assertEqual(classify_material(32,32,bytes([70,75,68,255])*1024),"none")

class HUDCoverageTests(unittest.TestCase):
    def test_soft_coverage_keeps_interior_and_bleeds_bright_edges(self):
        with tempfile.TemporaryDirectory() as directory:
            source=Path(directory)/"source.png";output=Path(directory)/"output.png"
            write_png(source,2,1,bytes([0,0,0,0,255,240,90,255]))
            row=bytes([0,0,0,0])*4+bytes([255,240,90,255])*4
            write_png(output,8,4,row*4);preserve_alpha(source,output,smooth=True)
            w,h,pixels=read_png_rgba(output)
            self.assertEqual(pixels[3],0);self.assertEqual(pixels[7*4+3],255)
            self.assertGreater(pixels[3*4+3],0);self.assertLess(pixels[3*4+3],255)
            self.assertEqual(pixels[3*4:3*4+3],bytes([255,240,90]))

if __name__ == "__main__":
    unittest.main()
