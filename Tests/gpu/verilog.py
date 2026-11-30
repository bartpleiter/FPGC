"""The RTL and test folders of the FSX."""

from fpgc.config import CONFIG

from ..common.verilog import REPO, Area

CFG = CONFIG.gpu

GPU = Area(
    rtl_files=tuple(REPO / f for f in [*CFG.rtl_files, CFG.ddr_model]),
    include_dirs=(REPO / CFG.tests_dir,),
    build_dir=REPO / CFG.build_dir,
    wave_dir=REPO / CFG.wave_dir,
)
