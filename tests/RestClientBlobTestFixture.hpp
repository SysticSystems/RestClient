#pragma once

#include <gtest/gtest.h>
#include "FakeHttpServer/FakeBlobHttpServer.hpp"

namespace Systic::System::Net::RestClient::Test {

    class RestClientBlobTestFixture : public ::testing::Test {
    protected:
        FakeBlobHttpServer fakeServer_;

        void SetUp() override {
            ASSERT_TRUE(fakeServer_.start());
            ASSERT_TRUE(fakeServer_.isRunning());
        }

        void TearDown() override {
            fakeServer_.stop();
        }
    };

} // namespace Systic::System::Net::RestClient::Test