"""All settings of the fpgc commands. Paths are relative to the repository root."""

from pathlib import Path

from pydantic import BaseModel


class WebsiteConfig(BaseModel):
    source_dir: Path = Path("Website")
    theme_dir: Path = Path("Website/themes/hextra")
    site_dir: Path = Path("build/website")
    port: int = 8088
    deploy_target: str = "192.168.0.240:/home/bart/NFS/fpgc/"


class CpuConfig(BaseModel):
    top: str = "b32p4"
    # The RTL files used in simulation, linting and Quartus
    rtl_files: list[Path] = [
        Path("Hardware/cpu/b32p4.v"),
        Path("Hardware/cpu/cpu_hazard.v"),
        Path("Hardware/cpu/cpu_memory_map.v"),
        Path("Hardware/cpu/if/cpu_if.v"),
        Path("Hardware/cpu/id/cpu_id.v"),
        Path("Hardware/cpu/id/cpu_decoder.v"),
        Path("Hardware/cpu/id/cpu_regfile.v"),
        Path("Hardware/cpu/id/cpu_forward.v"),
        Path("Hardware/cpu/ex/cpu_ex.v"),
        Path("Hardware/cpu/ex/cpu_alu.v"),
        Path("Hardware/cpu/ex/cpu_branch.v"),
        Path("Hardware/cpu/ex/cpu_multiplier.v"),
        Path("Hardware/cpu/ex/cpu_divider.v"),
        Path("Hardware/cpu/mem/cpu_mem.v"),
        Path("Hardware/cpu/mem/cpu_read_align.v"),
        Path("Hardware/cpu/mem/cpu_write_align.v"),
        Path("Hardware/cpu/mem/cpu_stack.v"),
        Path("Hardware/cpu/mem/cpu_io_regs.v"),
        Path("Hardware/cpu/mem/cpu_interrupts.v"),
        Path("Hardware/cpu/wb/cpu_wb.v"),
        Path("Hardware/cpu/cache/cpu_l1i.v"),
        Path("Hardware/cpu/cache/cpu_l1d.v"),
        Path("Hardware/cpu/cache/cpu_cache_controller.v"),
    ]
    tests_dir: Path = Path("Tests/cpu")
    modules_dir: Path = Path("Tests/cpu/modules")
    gtkwave_rc: Path = Path("Tests/common/gtkwaverc")
    build_dir: Path = Path("build/cpu")
    wave_dir: Path = Path("build/cpu/wave")
    tool_dirs: list[Path] = [Path("Toolchain/b32asm"), Path("Tools/b32sim")]
    harness_dir: Path = Path("Hardware/cpu/harness")
    harness_top: str = "b32p4_harness"
    timing_dir: Path = Path("build/cpu/timing")
    quartus_bin: Path = Path("/home/bart/altera_lite/25.1std/quartus/bin")
    device: str = "EP4CE40F23I7"
    clock_period_ns: float = 10.0  # the CPU clock, on the clk pin of other tops
    board_clock_period_ns: float = 20.0  # clk_50, into the harness's PLL


class IoConfig(BaseModel):
    # The RTL files of the device bridge and the devices
    rtl_files: list[Path] = [
        Path("Hardware/io/device_bridge.v"),
        Path("Hardware/io/board_io.v"),
        Path("Hardware/io/cycle_counter.v"),
        Path("Hardware/io/timer.v"),
        Path("Hardware/io/fifo.v"),
        Path("Hardware/io/uart_rx.v"),
        Path("Hardware/io/uart_tx.v"),
        Path("Hardware/io/uart.v"),
        Path("Hardware/io/spi.v"),
    ]
    tests_dir: Path = Path("Tests/io")
    gtkwave_rc: Path = Path("Tests/common/gtkwaverc")
    build_dir: Path = Path("build/io")
    wave_dir: Path = Path("build/io/wave")


class SdramConfig(BaseModel):
    # The RTL file of the SDRAM controller
    rtl_files: list[Path] = [Path("Hardware/sdram/sdram_controller.v")]
    # The model of one SDRAM chip, only for simulation
    chip_model: Path = Path("Tests/sdram/sdram_chip.v")
    tests_dir: Path = Path("Tests/sdram")
    gtkwave_rc: Path = Path("Tests/common/gtkwaverc")
    build_dir: Path = Path("build/sdram")
    wave_dir: Path = Path("build/sdram/wave")


class SystemConfig(BaseModel):
    top: str = "fpgc"
    # The RTL files of the top level, used in simulation, linting and Quartus. The CPU's,
    # the I/O devices' and the SDRAM controller's files come on top of these.
    rtl_files: list[Path] = [
        Path("Hardware/system/fpgc.v"),
        Path("Hardware/system/reset_control.v"),
        Path("Hardware/system/activity_leds.v"),
        Path("Hardware/system/rom.v"),
    ]
    # The PLL, only for Quartus. Simulation and linting use pll_model instead.
    pll_file: Path = Path("Hardware/system/system_pll.v")
    pll_model: Path = Path("Tests/system/system_pll.v")
    pins_file: Path = Path("Hardware/system/pins.qsf")
    sdc_file: Path = Path("Hardware/system/fpgc.sdc")
    boot_rom: Path = Path("Software/boot/boot.asm")
    tests_dir: Path = Path("Tests/system")
    gtkwave_rc: Path = Path("Tests/common/gtkwaverc")
    build_dir: Path = Path("build/system")
    quartus_dir: Path = Path("build/system/quartus")
    wave_dir: Path = Path("build/system/wave")


class GpuConfig(BaseModel):
    # The RTL files of the FSX
    rtl_files: list[Path] = [
        Path("Hardware/gpu/fsx.v"),
        Path("Hardware/gpu/fsx_ram.v"),
        Path("Hardware/gpu/fsx_renderer.v"),
        Path("Hardware/gpu/fsx_timing.v"),
        Path("Hardware/gpu/tmds_encoder.v"),
        Path("Hardware/gpu/hdmi_serializer.v"),
    ]
    # Altera's DDR output registers, only for simulation and linting. Quartus has its own.
    ddr_model: Path = Path("Tests/gpu/altddio_out.v")
    tests_dir: Path = Path("Tests/gpu")
    gtkwave_rc: Path = Path("Tests/common/gtkwaverc")
    build_dir: Path = Path("build/gpu")
    wave_dir: Path = Path("build/gpu/wave")
    screenshot_dir: Path = Path("build/gpu/screenshots")


class CConfig(BaseModel):
    # The C tools and libc, built by make in their own folders
    toolchain_dir: Path = Path("Toolchain")
    emu_dir: Path = Path("Tools/b32emu")
    build_dir: Path = Path("build/c")


class BoardConfig(BaseModel):
    port: str = "/dev/ttyUSB0"  # the USB serial chip
    baud: int = 1_000_000
    jtag_cable: str = "USB-Blaster"  # as `quartus_pgm -l` lists it
    flash_writer: Path = Path("Software/programs/flash_writer.asm")
    # The FPGA's configuration flash (a W25Q64JV), as Quartus knows it, and the FPGA
    # that writes it over JTAG
    config_flash: str = "EPCQ64"
    flash_loader: str = "EP4CE40"


class Config(BaseModel):
    build_dir: Path = Path("build")
    cpu: CpuConfig = CpuConfig()
    io: IoConfig = IoConfig()
    sdram: SdramConfig = SdramConfig()
    system: SystemConfig = SystemConfig()
    gpu: GpuConfig = GpuConfig()
    c: CConfig = CConfig()
    board: BoardConfig = BoardConfig()
    website: WebsiteConfig = WebsiteConfig()


CONFIG = Config()
