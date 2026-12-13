#pragma once

#include <gtest/gtest.h>
#include "FakeHttpServer/FakePostPutHttpServer.hpp"

namespace Systic::System::Net::RestClient::Test {

    class RestClientPostPutTestFixture : public ::testing::Test {
    protected:
        FakePostPutHttpServer fakeServer_;

        void SetUp() override {
            ASSERT_TRUE(fakeServer_.start());
        }

        void TearDown() override {
            fakeServer_.stop();
        }
    };

} // namespace Systic::System::Net::RestClient::Test