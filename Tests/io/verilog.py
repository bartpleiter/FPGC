"""The RTL and test folders of the I/O devices: the device bridge holds the FSX too,
with the model of the DDR outputs."""

from fpgc.config import CONFIG

from ..common.verilog import REPO, Area

CFG = CONFIG.io
GPU = CONFIG.gpu

IO = Area(
    rtl_files=tuple(REPO / f for f in [*CFG.rtl_files, *GPU.rtl_files, GPU.ddr_model]),
    include_dirs=(REPO / CFG.tests_dir,),
    build_dir=REPO / CFG.build_dir,
    wave_dir=REPO / CFG.wave_dir,
)
