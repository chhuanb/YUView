#include <filesource/FileSourceFFmpegFile.h>

#include <QString>
#include <gtest/gtest.h>

TEST(FFmpegRuntimeSmokeTest, OpensPackagedMp4)
{
  const auto fixture = qEnvironmentVariable("YUVIEW_FFMPEG_FIXTURE");
  if (fixture.isEmpty())
    GTEST_SKIP() << "No packaged FFmpeg fixture configured";

  FileSourceFFmpegFile source;
  ASSERT_TRUE(source.openFile(fixture, nullptr, nullptr, false));
  EXPECT_EQ(source.getSequenceSizeSamples(), Size(32, 32));
  EXPECT_TRUE(source.getNextPacket());
}
