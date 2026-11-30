// Simulation model of system_pll (Hardware/system/system_pll.v), for the testbenches
// and linting. It passes its input clock through, so a testbench drives sys_clk_50 at
// 100 MHz, and gives it 7.9 ns later as the SDRAM's clock. It makes the HDMI clocks of
// 25 and 125 MHz from the first rising edge on, so their rising edges fall on those of
// the 100 MHz clock every 40 ns, as the PLL's do. It sets
// `locked` after LOCK_CYCLES. A testbench can force `locked` to 0 to play a PLL that
// loses its lock. Its delay is in the testbench's time unit, ns.
module system_pll #(
    parameter LOCK_CYCLES = 20
) (
    input  wire clk_50,
    output wire clk_100,
    output reg  clk_sdram = 1'b0,
    output reg  clk_25 = 1'b0,
    output reg  clk_125 = 1'b0,
    output reg  locked = 1'b0
);

reg [7:0] cycles = 8'd0;

assign clk_100 = clk_50;

// verilator lint_off ASSIGNDLY
always @(clk_50)
    clk_sdram <= #7.9 clk_50;
// verilator lint_on ASSIGNDLY

// Only for simulation: Verilator lints without timing. The HDMI clocks slow a
// simulation down, so they only run when the testbench records the HDMI pins (+hdmi).
`ifndef VERILATOR
initial begin
    if (!$test$plusargs("hdmi"))
        wait (0);
    @(posedge clk_50);
    forever begin
        clk_25 = 1'b1;
        #20;
        clk_25 = 1'b0;
        #20;
    end
end

initial begin
    if (!$test$plusargs("hdmi"))
        wait (0);
    @(posedge clk_50);
    forever begin
        clk_125 = 1'b1;
        #4;
        clk_125 = 1'b0;
        #4;
    end
end
`endif

always @(posedge clk_100) begin
    if (cycles != LOCK_CYCLES[7:0])
        cycles <= cycles + 8'd1;
    locked <= cycles == LOCK_CYCLES[7:0];
end

endmodule
