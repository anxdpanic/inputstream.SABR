/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "StreamInfo.h"

namespace sabr
{

namespace
{

STREAMCODEC_PROFILE H264Profile(int profileIdc)
{
  switch (profileIdc)
  {
    case 66:
      return H264CodecProfileBaseline;
    case 77:
      return H264CodecProfileMain;
    case 88:
      return H264CodecProfileExtended;
    case 100:
      return H264CodecProfileHigh;
    case 110:
      return H264CodecProfileHigh10;
    case 122:
      return H264CodecProfileHigh422;
    case 244:
      return H264CodecProfileHigh444Predictive;
    default:
      return CodecProfileUnknown;
  }
}

/*! A profile counted from a codec's first Kodi profile, when the codec has that many. */
STREAMCODEC_PROFILE CountedProfile(STREAMCODEC_PROFILE first, int profile, int count)
{
  if (profile < 0 || profile >= count)
    return CodecProfileUnknown;
  return static_cast<STREAMCODEC_PROFILE>(first + profile);
}

INPUTSTREAM_COLORRANGE KodiRange(media::ColourRange range)
{
  switch (range)
  {
    case media::ColourRange::LIMITED:
      return INPUTSTREAM_COLORRANGE_LIMITED;
    case media::ColourRange::FULL:
      return INPUTSTREAM_COLORRANGE_FULLRANGE;
    default:
      return INPUTSTREAM_COLORRANGE_UNKNOWN;
  }
}

kodi::addon::InputstreamMasteringMetadata KodiMastering(const media::MasteringDisplay& display)
{
  kodi::addon::InputstreamMasteringMetadata metadata;
  metadata.SetPrimaryR_ChromaticityX(display.primaries[0][0]);
  metadata.SetPrimaryR_ChromaticityY(display.primaries[0][1]);
  metadata.SetPrimaryG_ChromaticityX(display.primaries[1][0]);
  metadata.SetPrimaryG_ChromaticityY(display.primaries[1][1]);
  metadata.SetPrimaryB_ChromaticityX(display.primaries[2][0]);
  metadata.SetPrimaryB_ChromaticityY(display.primaries[2][1]);
  metadata.SetWhitePoint_ChromaticityX(display.whitePoint[0]);
  metadata.SetWhitePoint_ChromaticityY(display.whitePoint[1]);
  metadata.SetLuminanceMax(display.luminanceMax);
  metadata.SetLuminanceMin(display.luminanceMin);
  return metadata;
}

kodi::addon::InputstreamContentlightMetadata KodiContentLight(const media::Colour& colour)
{
  kodi::addon::InputstreamContentlightMetadata metadata;
  metadata.SetMaxCll(colour.maxContentLight);
  metadata.SetMaxFall(colour.maxFrameAverageLight);
  return metadata;
}

/*! The colour code points and HDR metadata; Kodi's enums use the same ISO/IEC 23001-8 numbers. */
void DescribeColour(const media::Colour& colour, kodi::addon::InputstreamInfo& info)
{
  info.SetColorSpace(static_cast<INPUTSTREAM_COLORSPACE>(colour.matrix));
  info.SetColorPrimaries(static_cast<INPUTSTREAM_COLORPRIMARIES>(colour.primaries));
  info.SetColorTransferCharacteristic(static_cast<INPUTSTREAM_COLORTRC>(colour.transfer));
  info.SetColorRange(KodiRange(colour.range));
  if (colour.hasMasteringDisplay)
    info.SetMasteringMetadata(KodiMastering(colour.masteringDisplay));
  if (colour.hasContentLight)
    info.SetContentLightMetadata(KodiContentLight(colour));
}

void DescribeVideo(const media::TrackInfo& track, kodi::addon::InputstreamInfo& info)
{
  info.SetStreamType(INPUTSTREAM_TYPE_VIDEO);
  info.SetWidth(track.width);
  info.SetHeight(track.height);
  DescribeColour(track.colour, info);
}

void DescribeAudio(const media::TrackInfo& track, kodi::addon::InputstreamInfo& info)
{
  info.SetStreamType(INPUTSTREAM_TYPE_AUDIO);
  info.SetChannels(track.channels);
  info.SetSampleRate(track.sampleRate);
  info.SetBitsPerSample(track.bitsPerSample);
}

} // namespace

STREAMCODEC_PROFILE KodiProfile(const std::string& codec, int profile)
{
  if (codec == "h264")
    return H264Profile(profile);
  if (codec == "vp9")
    return CountedProfile(VP9CodecProfile0, profile, 4);
  if (codec == "av1")
    return CountedProfile(AV1CodecProfileMain, profile, 3);
  return CodecProfileUnknown;
}

void DescribeAudioTrack(const AudioTrack& track, kodi::addon::InputstreamInfo& info)
{
  info.SetLanguage(track.language);
  info.SetName(track.name);
  uint32_t flags = INPUTSTREAM_FLAG_NONE;
  if (track.isDefault)
    flags |= INPUTSTREAM_FLAG_DEFAULT;
  if (track.original)
    flags |= INPUTSTREAM_FLAG_ORIGINAL;
  if (track.dubbed)
    flags |= INPUTSTREAM_FLAG_DUB;
  info.SetFlags(flags);
}

void DescribeTrack(const media::TrackInfo& track, kodi::addon::InputstreamInfo& info)
{
  info.SetCodecName(track.codec);
  info.SetCodecProfile(KodiProfile(track.codec, track.profile));
  info.SetExtraData(track.extraData);
  if (track.type == media::TrackType::VIDEO)
    DescribeVideo(track, info);
  else
    DescribeAudio(track, info);
}

} // namespace sabr
