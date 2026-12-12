#pragma once
#include "Renderer/Backend.h"
#include <dshow.h>
#include <dvdmedia.h>

struct MediaFormat
{
    VideoFrame frame;
    REFERENCE_TIME averageDuration = 0;
    bool interlaced = false, topFieldFirst = true;
    RECT source = {};
    VIDEOINFOHEADER basic = {};
};

HRESULT ParseFormat(const AM_MEDIA_TYPE& type, MediaFormat& out);
// The type with the row layout we read best: bottom-up RGB (positive height)
// turned top-down, YUV rows widened to a multiple of 64 bytes with the picture
// in rcSource. Returns false when the type stays unchanged.
bool MakePreferredLayout(AM_MEDIA_TYPE& type);

struct HdrSideDataStatus
{
    HRESULT interfaceResult = E_NOINTERFACE, masteringResult = E_NOINTERFACE, lightResult = E_NOINTERFACE,
            dynamicResult = E_NOINTERFACE;
    size_t masteringBytes = 0, lightBytes = 0, dynamicBytes = 0;
    bool mastering = false, light = false, dynamic = false, dynamicLegacy = false;
    HRESULT doviResult = E_NOINTERFACE;
    size_t doviBytes = 0;
    bool dovi = false;
};

// dolbyVision false leaves a decoder's Dolby Vision metadata unused.
HdrSideDataStatus ReadHdrSideData(IMediaSample* sample, VideoFrame& frame, bool dolbyVision = true);

// Dolby Vision is left out only where the base layer is a picture of its own:
// HDR10 (PQ) or HLG, as in Profile 7 and 8. Profile 5 has no such base layer
// (its picture is IPT) and always keeps Dolby Vision.
inline bool KeepsDolbyVision(const VideoFrame& base, bool preferred, int profile)
{
    return preferred || profile == 5 ||
           !(base.color.transfer == PL_COLOR_TRC_PQ || base.color.transfer == PL_COLOR_TRC_HLG);
}

// SDR has a fixed brightness. HDR values in such a file (e.g. MaxCLL 1000 in
// YouTube downloads) would have it tone mapped as HDR (issue 90).
inline void DropHdrMetadataOfSdr(VideoFrame& frame)
{
    if (frame.dovi || pl_color_transfer_is_hdr(frame.color.transfer))
        return;
    frame.color.hdr = {};
    frame.hdr10Plus = false;
}

// True when the decoder attached Dolby Vision metadata to this sample.
bool HasDoviSideData(IMediaSample*);
// Applies decoder-layout (V2) Dolby Vision side data supplied by another source.
bool ApplyDoviSideData(const std::vector<BYTE>&, VideoFrame&);
// True when the decoder attached HDR10+ dynamic metadata to this sample.
bool HasHdr10PlusSideData(IMediaSample*);
// Applies decoder-layout HDR10+ side data supplied by another source.
bool ApplyHdr10PlusSideData(const std::vector<BYTE>&, VideoFrame&);
