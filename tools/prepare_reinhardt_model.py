"""Compatibility entry point for the shared GLB player preparation tool."""
from pathlib import Path
import runpy
runpy.run_path(str(Path(__file__).with_name('prepare_hd_player_model.py')),run_name='__main__')
