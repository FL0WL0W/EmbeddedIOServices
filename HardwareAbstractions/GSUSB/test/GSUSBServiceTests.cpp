#include <gtest/gtest.h>
#include "CommunicationService_GSUSB.h"
#include "CANService_GSUSB.h"
#include <array>

using namespace EmbeddedIOServices;

namespace {
class USBMock : public IUSBHostService {
public:
    bool Opened = false;
    std::vector<Completion> Reads;
    std::deque<Completion> Writes;
    std::vector<std::pair<uint8_t, std::vector<uint8_t>>> Controls;
    size_t MaximumWrites = 0;

    bool Ready() const override { return Opened; }
    void Open(USBDeviceFilter filter, Completion done) override {
        EXPECT_EQ(filter.VendorId, 0x1D50);
        EXPECT_EQ(filter.ProductId, 0x606F);
        EXPECT_EQ(filter.InterfaceClass, 0xFF);
        Opened = true;
        USBTransferResult result;
        result.Interface = {2, 1, 32, 3};
        done(std::move(result));
    }
    void ControlIn(USBControlRequest request, size_t length, Completion done) override {
        EXPECT_EQ(request.Request, 4);
        EXPECT_EQ(request.Index, 2);
        EXPECT_EQ(length, 40u);
        USBTransferResult result;
        for (uint32_t word : {8u, 48000000u, 1u, 16u, 1u, 8u, 4u, 1u, 1024u, 1u})
            for (unsigned shift = 0; shift < 32; shift += 8)
                result.Data.push_back(uint8_t(word >> shift));
        done(std::move(result));
    }
    void ControlOut(USBControlRequest request, std::vector<uint8_t> data, Completion done) override {
        EXPECT_EQ(request.Index, 2);
        EXPECT_EQ(request.RequestType, USBControlRequest::Type::Vendor);
        EXPECT_EQ(request.RequestRecipient, USBControlRequest::Recipient::Interface);
        USBTransferResult result;
        result.Transferred = data.size();
        Controls.emplace_back(request.Request, std::move(data));
        done(std::move(result));
    }
    void BulkIn(uint8_t endpoint, size_t length, Completion done) override {
        EXPECT_EQ(endpoint, 1);
        EXPECT_EQ(length, 32u);
        Reads.push_back(std::move(done));
    }
    void BulkOut(uint8_t endpoint, std::vector<uint8_t> data, Completion done) override {
        EXPECT_EQ(endpoint, 3);
        EXPECT_EQ(data.size(), 20u);
        Writes.push_back(std::move(done));
        MaximumWrites = std::max(MaximumWrites, Writes.size());
    }
    void Close(Completion done) override {
        Opened = false;
        auto reads = std::move(Reads);
        for (auto &read : reads) if (read) read({"closed"});
        done({});
    }
    void Receive(size_t index, uint8_t marker, uint8_t flags = 0) {
        USBTransferResult result;
        result.Data.resize(20);
        result.Data[0] = marker;
        result.Data[10] = flags;
        auto callback = std::move(Reads.at(index));
        callback(std::move(result));
    }
    void CompleteWrite() {
        auto done = std::move(Writes.front());
        Writes.pop_front();
        USBTransferResult result;
        result.Transferred = 20;
        done(std::move(result));
    }
};
}

TEST(GSUSBServiceTests, ConfiguresAndStreamsOnGenericUSBHost) {
    USBMock usb;
    CommunicationService_GSUSB service(&usb);
    const auto success = [](std::string error) { EXPECT_TRUE(error.empty()) << error; };
    service.Connect(success);
    ASSERT_TRUE(service.Ready());
    ASSERT_EQ(usb.Reads.size(), 16u);
    ASSERT_EQ(usb.Controls.size(), 1u);
    EXPECT_EQ(usb.Controls[0].second, (std::vector<uint8_t>{0xef, 0xbe, 0, 0}));
    service.Configure(500000, true, false, success);
    ASSERT_EQ(usb.Controls.size(), 4u);
    EXPECT_EQ(usb.Controls[3].second, (std::vector<uint8_t>{1, 0, 0, 0, 8, 0, 0, 0}));

    std::vector<uint8_t> received;
    service.RegisterReceiveCallBack([&](auto *, const void *data, size_t length) {
        received.push_back(static_cast<const uint8_t *>(data)[0]);
        return length;
    });
    usb.Receive(1, 2);
    EXPECT_TRUE(received.empty());
    usb.Receive(0, 1);
    EXPECT_EQ(received, (std::vector<uint8_t>{1, 2}));
    EXPECT_EQ(usb.Reads.size(), 18u);

    unsigned sent = 0;
    for (unsigned i = 0; i < 25; ++i)
        service.SendAsync(std::vector<uint8_t>(20), [&](std::string error) { success(error); ++sent; });
    ASSERT_EQ(usb.Writes.size(), 10u);
    bool stopped = false;
    service.StopCAN([&](std::string error) { success(error); stopped = true; });
    EXPECT_FALSE(stopped);
    while (!usb.Writes.empty()) usb.CompleteWrite();
    EXPECT_EQ(sent, 25u);
    EXPECT_EQ(usb.MaximumWrites, 10u);
    EXPECT_TRUE(stopped);
    EXPECT_EQ(usb.Controls.back().second, (std::vector<uint8_t>(8, 0)));
    service.Configure(500000, false, false, success);
    usb.Receive(2, 3, 1);
    EXPECT_FALSE(service.Ready());
    EXPECT_EQ(service.Error(), "CANable receive queue overflow.");
    service.Close(success);
    EXPECT_FALSE(usb.Opened);
    service.Connect(success);
    EXPECT_TRUE(service.Ready());
    service.Close(success);
}

TEST(GSUSBServiceTests, VirtualISOTPEndpointAppliesAdapterFlowControl) {
    class ByteTransport : public ICommunicationService {
    public:
        std::vector<uint8_t> Sent;
        void Send(const void *data, size_t length) override {
            const auto *bytes = static_cast<const uint8_t *>(data);
            Sent.assign(bytes, bytes + length);
        }
    } bytes;
    CANService_GSUSB can(&bytes);
    ICANService *base = &can;
    auto *endpoint = base->GetISOTPService({0x7E8, 0}, {0x7E0, 0});
    EXPECT_EQ(endpoint, base->GetISOTPService({0x7E8, 0}, {0x7E0, 0}));
    // An incoming ISO-TP first frame, wrapped in a gs_usb RX record.
    const uint8_t firstFrame[20] = {
        0xFF, 0xFF, 0xFF, 0xFF, 0xE8, 0x07, 0, 0, 8, 0, 0, 0,
        0x10, 20, 1, 2, 3, 4, 5, 6
    };
    EXPECT_EQ(bytes.Receive(firstFrame, sizeof(firstFrame)), sizeof(firstFrame));
    ASSERT_EQ(bytes.Sent.size(), 20u);
    EXPECT_EQ(bytes.Sent[12], 0x30);
    EXPECT_EQ(bytes.Sent[13], 16);
    EXPECT_EQ(bytes.Sent[14], 0);
}
