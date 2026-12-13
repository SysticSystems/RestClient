#pragma once

#include <gtest/gtest.h>
#include "FakeHttpServer/FakeReadHttpServer.hpp"

namespace Systic::System::Net::RestClient::Test
{
    class RestClientTestFixture : public ::testing::Test {
    protected:
        FakeReadHttpServer fakeServer_;

        void SetUp() override {
            ASSERT_TRUE(fakeServer_.start());
            ASSERT_TRUE(fakeServer_.isRunning());
        }

        void TearDown() override {
            fakeServer_.stop();
        }
    };
}