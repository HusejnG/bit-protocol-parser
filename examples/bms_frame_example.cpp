// bms_frame_example.cpp
// Packs a BMS status update into a CAN-style frame -- the signal set the
// BMS node in automotive-ecu-simulator sends on the bus.
//
// Frame layout (48 of 64 bits used):
//   bits  0-15 : pack_voltage_v   unsigned, scale 0.01  -> 0.00 to 655.35 V
//   bits 16-31 : pack_current_a   signed,   scale 0.1   -> -3276.8 to 3276.7 A
//   bits 32-39 : state_of_charge  unsigned, scale 0.5   -> 0 to 127.5 %
//   bits 40-47 : temperature_c    unsigned, scale 1, offset -40 -> -40 to 215 C
//   bits 48-63 : reserved / padding

#include "signal_codec.h"

#include <iomanip>
#include <iostream>

int main() {
    std::vector<SignalSpec> bmsSignals = {
        {"pack_voltage_v",  16, /*signed=*/false, /*scale=*/0.01, /*offset=*/0.0},
        {"pack_current_a",  16, /*signed=*/true,  /*scale=*/0.1,  /*offset=*/0.0},
        {"state_of_charge",  8, /*signed=*/false, /*scale=*/0.5,  /*offset=*/0.0},
        {"temperature_c",    8, /*signed=*/false, /*scale=*/1.0,  /*offset=*/-40.0},
    };

    // A plausible mid-discharge reading: 364.80V pack, drawing 45.0A,
    // 62.5% state of charge, 31C pack temperature.
    std::vector<double> readings = {364.80, 45.0, 62.5, 31.0};

    std::vector<std::uint8_t> frame = encodeFrame(bmsSignals, readings);

    std::cout << "Encoded CAN frame (" << frame.size() << " bytes): ";
    for (auto byte : frame) {
        std::cout << std::hex << std::setw(2) << std::setfill('0')
                  << static_cast<int>(byte) << " ";
    }
    std::cout << std::dec << "\n\n";

    std::vector<double> decoded = decodeFrame(bmsSignals, frame);

    std::cout << "Decoded signals:\n";
    for (std::size_t i = 0; i < bmsSignals.size(); ++i) {
        std::cout << "  " << bmsSignals[i].name << " = " << decoded[i] << "\n";
    }

    return 0;
}
