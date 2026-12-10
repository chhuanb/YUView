/*  This file is part of YUView - The YUV player with advanced analytics toolset
 *   <https://github.com/IENT/YUView>
 *   Copyright (C) 2015  Institut für Nachrichtentechnik, RWTH Aachen University, GERMANY
 *
 *   This program is free software; you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation; either version 3 of the License, or
 *   (at your option) any later version.
 *
 *   In addition, as a special exception, the copyright holders give
 *   permission to link the code of portions of this program with the
 *   OpenSSL library under certain conditions as described in each
 *   individual source file, and distribute linked combinations including
 *   the two.
 *
 *   You must obey the GNU General Public License in all respects for all
 *   of the code used other than OpenSSL. If you modify file(s) with this
 *   exception, you may extend this exception to your version of the
 *   file(s), but you are not obligated to do so. If you do not wish to do
 *   so, delete this exception statement from your version. If you delete
 *   this exception statement from all source files in the program, then
 *   also delete it here.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 *   GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *   along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "decoderBase.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QSettings>

namespace decoder
{

// Debug the decoder ( 0:off 1:interactive decoder only 2:caching decoder only 3:both)
#define DECODERBASE_DEBUG_OUTPUT 0
#if DECODERBASE_DEBUG_OUTPUT && !NDEBUG
#if DECODERBASE_DEBUG_OUTPUT == 1
#define DEBUG_DECODERBASE                                                                          \
  if (!isCachingDecoder)                                                                           \
  qDebug
#elif DECODERBASE_DEBUG_OUTPUT == 2
#define DEBUG_DECODERBASE                                                                          \
  if (isCachingDecoder)                                                                            \
  qDebug
#elif DECODERBASE_DEBUG_OUTPUT == 3
#define DEBUG_DECODERBASE                                                                          \
  if (isCachingDecoder)                                                                            \
    qDebug("c:");                                                                                  \
  else                                                                                             \
    qDebug("i:");                                                                                  \
  qDebug
#endif
#else
#define DEBUG_DECODERBASE(fmt, ...) ((void)0)
#endif

decoderBase::decoderBase(bool cachingDecoder)
{
  DEBUG_DECODERBASE("decoderBase::decoderBase create base%s", cachingDecoder ? " - caching" : "");
  isCachingDecoder = cachingDecoder;

  resetDecoder();
}

void decoderBase::resetDecoder()
{
  DEBUG_DECODERBASE("decoderBase::resetDecoder");
  this->decoderState = DecoderState::NeedsMoreData;
}

bool decoderBase::isSignalDifference(int signalID) const
{
  Q_UNUSED(signalID);
  return false;
}

std::optional<PixelFormatYUV> decoderBase::getPixelFormatYUV() const
{
  if (this->bitstreamFormat &&
      std::holds_alternative<PixelFormatYUV>(this->bitstreamFormat->pixelFormat))
    return std::get<PixelFormatYUV>(this->bitstreamFormat->pixelFormat);
  return {};
}

std::optional<PixelFormatRGB> decoderBase::getRGBPixelFormat() const
{
  if (this->bitstreamFormat &&
      std::holds_alternative<PixelFormatRGB>(this->bitstreamFormat->pixelFormat))
    return std::get<PixelFormatRGB>(this->bitstreamFormat->pixelFormat);
  return {};
}

void decoderBase::setDecodeSignal(int signalID, bool &decoderResetNeeded)
{
  if (signalID >= 0 && signalID < nrSignalsSupported())
    this->decodeSignal = signalID;
  decoderResetNeeded = false;
}

stats::FrameTypeData decoderBase::getCurrentFrameStatsForType(int typeId) const
{
  if (!this->statisticsEnabled())
    return {};

  return statisticsData->getFrameTypeData(typeId);
}

bool decoderBase::checkOrSetBitstreamFormat(const Size           &frameSize,
                                            const PixelFormatYUV &pixelFormatYUV)
{
  if (!this->bitstreamFormat)
    this->bitstreamFormat = {frameSize, pixelFormatYUV};
  else
  {
    // Check the values against the previously set values
    if (this->bitstreamFormat->frameSize != frameSize)
      return setErrorB("Received a frame of different size");
    if (this->getPixelFormatYUV() != pixelFormatYUV)
      return setErrorB("Received a frame with different pixel format");
  }
  return true;
}

void decoderBaseSingleLib::loadDecoderLibrary(QString specificLibrary)
{
  const auto tryLibrary = [this](const QString &candidate) {
    this->library.setFileName(candidate);
    if (!this->library.load())
      return false;

    this->resolveLibraryFunctionPointers();
    if (this->state() != DecoderState::Error)
    {
      this->libraryPath = candidate;
      return true;
    }

    qWarning().noquote() << candidate << this->decoderErrorString();
    this->library.unload();
    this->decoderState = DecoderState::NeedsMoreData;
    this->errorString.clear();
    return false;
  };

  QSettings settings;
  settings.beginGroup("Decoders");
  const auto names = this->getLibraryNames();
  QStringList directories;
  if (settings.value("CustomDecoderLibraries", !is_Q_OS_WIN).toBool())
  {
    if (!specificLibrary.isEmpty())
    {
      if (tryLibrary(specificLibrary))
        return;
      qWarning().noquote() << "Could not use custom decoder library" << specificLibrary
                           << "- trying automatic paths.";
    }
    const auto searchPath = settings.value("SearchPath").toString();
    if (!searchPath.isEmpty())
      directories.append(searchPath);
  }

  const auto applicationDir = QCoreApplication::applicationDirPath();
  directories << applicationDir + "/decoder" << applicationDir << applicationDir + "/libde265";
  if (!is_Q_OS_WIN)
  {
    const auto currentDir = QDir::currentPath();
    directories << currentDir << currentDir + "/decoder" << currentDir + "/libde265" << QString();
  }
  for (const auto &directory : directories)
    for (const auto &name : names)
      if (tryLibrary(directory.isEmpty() ? name : QDir(directory).absoluteFilePath(name)))
        return;

  this->setError("Could not load a compatible decoder library (" + names.join(", ") +
                 ").\nSee Help > Downloads for optional decoders.");
}

} // namespace decoder
