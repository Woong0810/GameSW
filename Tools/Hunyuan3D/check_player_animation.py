"""Compatibility entry point for current Walk/Run package validation."""
import runpy
from pathlib import Path
runpy.run_path(str(Path(__file__).with_name('check_player_locomotion.py')), run_name='__main__')
raise SystemExit(0)
