// Dual-port SRAM for the FSX's video memory
module fsx_ram #(
    parameter WIDTH = 8,
    parameter ADDR_BITS = 12
) (
    input  wire                 clk,

    input  wire [ADDR_BITS-1:0] cpu_addr,
    input  wire                 cpu_write,
    input  wire [WIDTH-1:0]     cpu_write_data,
    output reg  [WIDTH-1:0]     cpu_read_data,

    input  wire [ADDR_BITS-1:0] read_addr,
    output reg  [WIDTH-1:0]     read_data
);

reg [WIDTH-1:0] words [0:(1 << ADDR_BITS) - 1];

integer i;
initial
    for (i = 0; i < (1 << ADDR_BITS); i = i + 1)
        words[i] = {WIDTH{1'b0}};

always @(posedge clk) begin
    if (cpu_write) begin
        words[cpu_addr] <= cpu_write_data;
        cpu_read_data   <= cpu_write_data;
    end else begin
        cpu_read_data <= words[cpu_addr];
    end
end

always @(posedge clk)
    read_data <= words[read_addr];

endmodule
