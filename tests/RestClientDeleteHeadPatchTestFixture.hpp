#pragma once

#include <gtest/gtest.h>
#include "./FakeHttpServer/FakeDeletePatchHeadHttpServer.hpp"

namespace Systic::System::Net::RestClient::Test
{

class RestClientDeleteHeadPatchTestFixture : public ::testing::Test
{
protected:
    void SetUp() override
    {
        fakeServer_.resetCounters();
        if (!fakeServer_.isRunning())
        {
            ASSERT_TRUE(fakeServer_.start());
        }
    }

    void TearDown() override
    {
        fakeServer_.resetCounters();
    }

    FakeDeletePatchHeadHttpServer fakeServer_;
};

} // namespace Systic::System::Net::RestClient::Test