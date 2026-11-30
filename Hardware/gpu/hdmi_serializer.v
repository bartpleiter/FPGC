// Sends the symbols of the three lanes and the clock over the HDMI pins: two bits per
// cycle of the 125 MHz clock, the lowest bit first. Each N pin gets the inverted bits.
module hdmi_serializer (
    input  wire        clk_25,
    input  wire        clk_125,
    input  wire [29:0] symbols,  // red, green, blue: changes once per 40 ns
    output wire [3:0]  pins_p,   // clock, red, green, blue
    output wire [3:0]  pins_n
);

// Every 25 MHz edge is also an edge of the 100 and the 125 MHz clock, so each crossing
// is an ordinary path of 10 or 8 ns, and takes every symbol once
reg [29:0] held;

always @(posedge clk_25)
    held <= symbols;

reg [2:0] clk_count = 3'd0;
reg [9:0] red;
reg [9:0] green;
reg [9:0] blue;
reg [9:0] clock;

always @(posedge clk_125) begin
    clk_count <= clk_count == 3'd4 ? 3'd0 : clk_count + 3'd1;
    if (clk_count == 3'd0) begin
        red   <= held[29:20];
        green <= held[19:10];
        blue  <= held[9:0];
        clock <= 10'b0000011111;
    end else begin
        red   <= red >> 2;
        green <= green >> 2;
        blue  <= blue >> 2;
        clock <= clock >> 2;
    end
end

wire [3:0] first  = {clock[0], red[0], green[0], blue[0]};
wire [3:0] second = {clock[1], red[1], green[1], blue[1]};

altddio_out #(
    .intended_device_family("Cyclone IV E"),
    .lpm_type("altddio_out"),
    .power_up_high("OFF"),
    .width(8)
) ddr (
    .outclock(clk_125),
    .datain_h({first, ~first}),
    .datain_l({second, ~second}),
    .dataout({pins_p, pins_n})
);

endmodule
