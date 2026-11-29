// SPI controller for one bus, in mode 0
module spi #(
    parameter HALF_PERIOD = 1,  // cycles per half of the SPI clock
    parameter QUAD        = 0,  // receives can use all four data lines
    parameter READ_AHEAD  = 0   // after a word receive, the next words are received
) (
    input  wire        clk,
    input  wire        reset,

    // Transfers
    input  wire        send,           // sends send_data
    input  wire        receive,        // starts a receive, which sends 1s
    input  wire        word,           // with send or receive: 4 bytes, else 1
    input  wire [31:0] send_data,      // the first byte in bits 7:0
    input  wire        take,           // takes received
    output reg  [31:0] received,       // the first byte in bits 7:0
    output wire        ready,          // received holds what a receive gave
    output wire        busy,

    // Settings
    input  wire        configure,      // takes the two settings below
    input  wire        select_in,
    input  wire        quad_in,
    output reg         select,         // the chip select is low
    output reg         quad,           // receives use IO0 to IO3

    // The device's interrupt pin
    input  wire        irq_n,
    input  wire        configure_irq,  // takes irq_enable_in
    input  wire        irq_enable_in,
    output reg         irq_enable,
    output reg         irq_pin,        // synchronized, 1 is active
    output wire        irq,

    // Pins, IO0 is MOSI and IO1 is MISO on one line
    output reg         spi_clk,
    output reg         cs_n,
    output reg  [3:0]  io_out,
    output reg  [3:0]  io_enable,
    input  wire [3:0]  io_in
);

localparam [7:0] HALF = HALF_PERIOD;

reg [30:0] tx;         // the bits after the one on IO0
reg [31:0] rx;         // received into bit 0
reg [5:0]  clocks;     // SPI clocks left
reg [7:0]  count;      // cycles in this half of the clock
reg        high;       // the SPI clock is high
reg        wide;       // this transfer uses four lines
reg        words;      // this transfer is a word
reg        receiving;  // this transfer is a receive
reg        rose;       // the SPI clock rose at the last edge
reg        capture;    // io_sampled holds the bits of the last rise
reg        was_active;
reg        stream;     // word receives follow each other
reg        full;       // received holds what a receive gave
reg        rx_full;    // rx holds a receive that waits for received to be taken
reg [3:0]  io_sampled; // in the pins' input registers
reg        irq_sync;

wire running   = clocks != 6'd0;
wire half_done = count == HALF - 8'd1;
wire active    = running || rose || capture;
wire done      = was_active && !active && receiving;

// The next word of a stream starts when the last one is done and rx is free
wire next = stream && !active && !rx_full && !(done && full && !take);

assign irq   = irq_pin && irq_enable;
assign busy  = active || next || send || receive || configure;
assign ready = full && !send && !receive && !configure;  // they drop it

// The first byte on the bus is the low byte
wire [31:0] rx_word = words ? {rx[7:0], rx[15:8], rx[23:16], rx[31:24]} : {24'd0, rx[7:0]};

// One cycle after the rise, the device's bits are in the input registers
always @(posedge clk)
    io_sampled <= io_in;

always @(posedge clk) begin
    irq_sync <= !irq_n;
    irq_pin  <= irq_sync;
end

always @(posedge clk) begin
    if (reset) begin
        clocks     <= 6'd0;
        count      <= 8'd0;
        high       <= 1'b0;
        receiving  <= 1'b0;
        rose       <= 1'b0;
        capture    <= 1'b0;
        was_active <= 1'b0;
        stream     <= 1'b0;
        rx_full    <= 1'b0;
        full       <= 1'b0;
        select     <= 1'b0;
        quad       <= 1'b0;
        irq_enable <= 1'b0;
        spi_clk    <= 1'b0;
        cs_n       <= 1'b1;
        io_out     <= 4'b1111;
        io_enable  <= 4'b1101;
    end else begin
        rose       <= 1'b0;
        capture    <= rose;
        was_active <= active;

        if (configure_irq)
            irq_enable <= irq_enable_in;

        if (configure) begin
            select    <= select_in;
            cs_n      <= !select_in;
            quad      <= QUAD && quad_in;
            io_enable <= QUAD && quad_in ? 4'b0000 : 4'b1101;
        end

        // What a receive gave goes to received, or waits in rx while received is full
        if (take)
            full <= 1'b0;
        if (done && (!full || take)) begin
            received <= rx_word;
            full     <= 1'b1;
        end else if (done) begin
            rx_full <= 1'b1;
        end else if (take && rx_full) begin
            received <= rx_word;
            full     <= 1'b1;
            rx_full  <= 1'b0;
        end

        // Anything else than the next word ends a stream, and drops what it read
        if (send || receive || configure) begin
            stream  <= READ_AHEAD && receive && word;
            full    <= 1'b0;
            rx_full <= 1'b0;
        end

        // Start
        if (send || receive || next) begin
            wide      <= !send && quad;
            words     <= next || word;
            receiving <= !send;
            clocks    <= !send && quad ? (next || word ? 6'd8 : 6'd2)
                                       : (next || word ? 6'd32 : 6'd8);
            count     <= 8'd0;
            {io_out[0], tx} <= !send ? 32'hFFFFFFFF
                                     : {send_data[7:0], send_data[15:8],
                                        send_data[23:16], send_data[31:24]};
        end else if (running) begin
            if (!half_done) begin
                count <= count + 8'd1;
            end else if (!high) begin
                // The rise, where the device takes a bit
                count   <= 8'd0;
                high    <= 1'b1;
                spi_clk <= 1'b1;
                rose    <= 1'b1;
            end else begin
                // The fall, with the next bit
                count   <= 8'd0;
                high    <= 1'b0;
                spi_clk <= 1'b0;
                clocks  <= clocks - 6'd1;
                {io_out[0], tx} <= {tx, 1'b1};
            end
        end

        if (capture)
            rx <= wide ? {rx[27:0], io_sampled} : {rx[30:0], io_sampled[1]};
    end
end

endmodule
