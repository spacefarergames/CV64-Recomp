"""Regression checks for native textures whose material ignores alpha."""
from pathlib import Path
import tempfile,unittest
from PIL import Image
from resize_hd_pack import resize_texture

class ResizeTests(unittest.TestCase):
    def test_opaque_combiner_retains_rgb_with_unused_zero_alpha(self):
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);source=root/'source.png';native=root/'native.png';target=root/'result.png'
            image=Image.new('RGBA',(16,16),(190,38,22,0));image.save(source);image.save(native)
            resize_texture(source,native,target,(11,11),False)
            with Image.open(target) as result:
                self.assertEqual(result.getpixel((5,5)),(190,38,22,0))

    def test_visible_cutout_keeps_native_coverage(self):
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);source=root/'source.png';native=root/'native.png';target=root/'result.png'
            Image.new('RGBA',(16,16),(190,38,22,255)).save(source)
            image=Image.new('RGBA',(4,4),(0,0,0,0));image.putpixel((2,2),(255,255,255,255));image.save(native)
            resize_texture(source,native,target,(11,11),False)
            with Image.open(target) as result:
                expected=image.getchannel('A').resize((11,11),Image.Resampling.NEAREST)
                self.assertEqual(result.getchannel('A').tobytes(),expected.tobytes())

if __name__=='__main__':unittest.main()
