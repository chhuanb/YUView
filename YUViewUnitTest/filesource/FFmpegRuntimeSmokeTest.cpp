#include <decoder/decoderFFmpeg.h>
#include <filesource/FileSourceFFmpegFile.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QString>
#include <gtest/gtest.h>

TEST(FFmpegRuntimeSmokeTest, DecodesPackagedMp4)
{
  const auto fixture = qEnvironmentVariable("YUVIEW_FFMPEG_FIXTURE");
  if (fixture.isEmpty())
    GTEST_SKIP() << "No packaged FFmpeg fixture configured";

  const QTemporaryDir temp;
  ASSERT_TRUE(temp.isValid());
  const QDir directory(temp.path());
  ASSERT_TRUE(directory.mkdir(QStringLiteral("\u4e2d\u6587")));
  const auto filename = directory.filePath(QStringLiteral("\u4e2d\u6587/\u89c6\u9891.mp4"));
  ASSERT_TRUE(QFile::copy(fixture, filename));
  FileSourceFFmpegFile source;
  ASSERT_TRUE(source.openFile(filename, nullptr, nullptr, false));
  EXPECT_EQ(source.getSequenceSizeSamples(), Size(32, 32));
#ifdef Q_OS_WIN
  const auto libraries = source.getLibraryPaths();
  ASSERT_EQ(libraries.size(), 12);
  for (qsizetype index = 1; index < libraries.size(); index += 3)
    EXPECT_EQ(QFileInfo(libraries.at(index)).absolutePath(), QCoreApplication::applicationDirPath());
#endif
  decoder::decoderFFmpeg videoDecoder(source.getVideoCodecPar());
  ASSERT_EQ(videoDecoder.state(), decoder::DecoderState::NeedsMoreData);
  for (int i = 0; i < 2 && videoDecoder.state() == decoder::DecoderState::NeedsMoreData; ++i)
  {
    auto packet = source.getNextPacket();
    ASSERT_TRUE(packet);
    videoDecoder.pushAVPacket(packet);
  }
  if (videoDecoder.state() == decoder::DecoderState::NeedsMoreData)
  {
    FFmpeg::AVPacketWrapper endOfStream;
    videoDecoder.pushAVPacket(endOfStream);
  }

  ASSERT_TRUE(videoDecoder.decodeNextFrame());
  const auto frame = videoDecoder.getRawFrameData();
  const int lumaSize = 32 * 32;
  const int chromaSize = 16 * 16;
  ASSERT_EQ(frame.size(), lumaSize + 2 * chromaSize);
  EXPECT_EQ(frame.left(lumaSize), QByteArray(lumaSize, '\x10'));
  EXPECT_EQ(frame.mid(lumaSize), QByteArray(2 * chromaSize, '\x80'));
}
