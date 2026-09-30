// test_bit_codec.cpp

#include <gtest/gtest.h>

#include "bit_reader.h"
#include "bit_writer.h"
#include "signal_codec.h"

// ---- BitWriter / BitReader round trips -------------------------------

TEST(BitIO, RoundTripUnsignedVariousWidths) {
    for (unsigned width : {1u, 3u, 7u, 8u, 9u, 16u, 17u, 32u, 63u, 64u}) {
        std::vector<std::uint8_t> buffer;
        BitWriter writer(buffer);
        std::uint64_t maxValue = (width >= 64) ? ~0ULL : ((1ULL << width) - 1);

        writer.writeBits(maxValue, width);

        BitReader reader(buffer);
        EXPECT_EQ(reader.readBits(width), maxValue) << "width=" << width;
    }
}

TEST(BitIO, RoundTripUnalignedFields) {
    // Fields that deliberately straddle byte boundaries -- the case a
    // naive byte-at-a-time encoder gets wrong.
    std::vector<std::uint8_t> buffer;
    BitWriter writer(buffer);
    writer.writeBits(0x5, 3);      // 3 bits
    writer.writeBits(0x2A, 6);     // 6 bits, crosses into byte 1
    writer.writeBits(0x1FF, 9);    // 9 bits, crosses into byte 2

    BitReader reader(buffer);
    EXPECT_EQ(reader.readBits(3), 0x5u);
    EXPECT_EQ(reader.readBits(6), 0x2Au);
    EXPECT_EQ(reader.readBits(9), 0x1FFu);
}

TEST(BitIO, SignedRoundTripNegativeValues) {
    std::vector<std::uint8_t> buffer;
    BitWriter writer(buffer);
    writer.writeSigned(-1, 12);
    writer.writeSigned(-2048, 12);  // min value for 12-bit signed
    writer.writeSigned(2047, 12);   // max value for 12-bit signed

    BitReader reader(buffer);
    EXPECT_EQ(reader.readSigned(12), -1);
    EXPECT_EQ(reader.readSigned(12), -2048);
    EXPECT_EQ(reader.readSigned(12), 2047);
}

TEST(BitIO, MultipleFieldsPackTightlyWithNoWastedBits) {
    std::vector<std::uint8_t> buffer;
    BitWriter writer(buffer);
    writer.writeBits(0b101, 3);
    writer.writeBits(0b11, 2);
    writer.writeBits(0b1010, 4);
    // 3 + 2 + 4 = 9 bits -> should occupy exactly 2 bytes.
    EXPECT_EQ(buffer.size(), 2u);
}

TEST(BitIO, AlignToByteInsertsCorrectPadding) {
    std::vector<std::uint8_t> buffer;
    BitWriter writer(buffer);
    writer.writeBits(0x1, 1);
    writer.alignToByte();
    EXPECT_EQ(writer.bitPosition(), 8u);
    writer.writeBits(0xFF, 8);
    EXPECT_EQ(buffer.size(), 2u);
}

// ---- Signal codec (scale/offset semantics) ----------------------------

TEST(SignalCodec, UnsignedScaleRoundTrip) {
    SignalSpec spec{"voltage", 16, false, 0.01, 0.0};
    std::vector<std::uint8_t> buffer;
    BitWriter writer(buffer);
    encodeSignal(writer, spec, 364.80);

    BitReader reader(buffer);
    double decoded = decodeSignal(reader, spec);
    EXPECT_NEAR(decoded, 364.80, 0.01);
}

TEST(SignalCodec, SignedScaleRoundTripNegative) {
    SignalSpec spec{"current", 16, true, 0.1, 0.0};
    std::vector<std::uint8_t> buffer;
    BitWriter writer(buffer);
    encodeSignal(writer, spec, -120.5);

    BitReader reader(buffer);
    double decoded = decodeSignal(reader, spec);
    EXPECT_NEAR(decoded, -120.5, 0.1);
}

TEST(SignalCodec, OffsetAppliedCorrectly) {
    // Classic automotive temperature encoding: raw 0-255, offset -40.
    SignalSpec spec{"temperature_c", 8, false, 1.0, -40.0};
    std::vector<std::uint8_t> buffer;
    BitWriter writer(buffer);
    encodeSignal(writer, spec, 31.0);

    BitReader reader(buffer);
    double decoded = decodeSignal(reader, spec);
    EXPECT_NEAR(decoded, 31.0, 1.0);
}

TEST(SignalCodec, FullBmsFrameRoundTrip) {
    std::vector<SignalSpec> specs = {
        {"pack_voltage_v",  16, false, 0.01, 0.0},
        {"pack_current_a",  16, true,  0.1,  0.0},
        {"state_of_charge",  8, false, 0.5,  0.0},
        {"temperature_c",    8, false, 1.0, -40.0},
    };
    std::vector<double> values = {364.80, -45.0, 62.5, 31.0};

    auto frame = encodeFrame(specs, values);
    EXPECT_EQ(frame.size(), 6u); // 48 bits = 6 bytes

    auto decoded = decodeFrame(specs, frame);
    ASSERT_EQ(decoded.size(), values.size());
    for (std::size_t i = 0; i < values.size(); ++i) {
        EXPECT_NEAR(decoded[i], values[i], specs[i].scale)
            << "signal: " << specs[i].name;
    }
}

TEST(SignalCodec, OutOfRangeValuesSaturateInsteadOfWrapping) {
    // Without saturation, 999 V in a 16-bit, 0.01 V signal wraps around to
    // 343.64 V, and -50 C in an 8-bit signal with a -40 C offset wraps to
    // 206 C: plausible-looking values that are simply wrong.
    SignalSpec voltage{"pack_voltage_v", 16, false, 0.01, 0.0};
    SignalSpec temperature{"temperature_c", 8, false, 1.0, -40.0};
    SignalSpec current{"pack_current_a", 12, true, 0.1, 0.0};

    auto buffer = encodeFrame({voltage, temperature, temperature, current, current},
                              {999.0, -50.0, 300.0, 1000.0, -1000.0});
    auto values = decodeFrame({voltage, temperature, temperature, current, current}, buffer);

    EXPECT_NEAR(values[0], 655.35, 1e-9);  // 16-bit unsigned maximum
    EXPECT_NEAR(values[1], -40.0, 1e-9);   // raw 0
    EXPECT_NEAR(values[2], 215.0, 1e-9);   // raw 255
    EXPECT_NEAR(values[3], 204.7, 1e-9);   // 12-bit signed maximum (2047)
    EXPECT_NEAR(values[4], -204.8, 1e-9);  // 12-bit signed minimum (-2048)
}
