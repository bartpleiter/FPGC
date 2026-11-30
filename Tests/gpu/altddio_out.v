// Simulation model of Altera's altddio_out (the DDR output registers in the pins), for
// the testbenches and linting, with the ports and parameters that the FSX uses. Both
// bits are taken at the rising edge: datain_h is the output while the clock is high,
// datain_l while it's low.
/* verilator lint_off UNUSEDPARAM */
module altddio_out #(
    parameter intended_device_family = "Cyclone IV E",
    parameter lpm_type = "altddio_out",
    parameter power_up_high = "OFF",
    parameter width = 1
) (
/* verilator lint_on UNUSEDPARAM */
    input  wire             outclock,
    input  wire [width-1:0] datain_h,
    input  wire [width-1:0] datain_l,
    output wire [width-1:0] dataout
);

reg [width-1:0] high = {width{1'b0}};
reg [width-1:0] low = {width{1'b0}};
reg [width-1:0] low_out = {width{1'b0}};

always @(posedge outclock) begin
    high <= datain_h;
    low  <= datain_l;
end

always @(negedge outclock)
    low_out <= low;

assign dataout = outclock ? high : low_out;

endmodule
