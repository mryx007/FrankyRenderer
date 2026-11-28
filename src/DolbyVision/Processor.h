#pragma once
#include "Renderer/MediaFormat.h"
#include <wrl/client.h>
#include <memory>
#include <vector>

// Static HDR10 metadata from the container header (MKV Colour, MP4 mdcv/clli)
// or from the stream (mastering display and content light level SEI).
struct StaticHdr
{
    bool mastering = false, light = false;
    pl_hdr_metadata hdr = {};
};

// Local file feeding the video path upstream of `upstream` (or the graph's only
// file source while the pin is unconnected); empty for streams.
std::wstring SourcePath(IFilterGraph* graph, IPin* upstream);

// Internal local-file supplementation. No registered DirectShow filter is needed.
class DvProcessor
{
    struct State;
    std::unique_ptr<State> state;

  public:
    DvProcessor();
    ~DvProcessor();
    HRESULT CheckFormat(IFilterGraph*, IPin*, const MediaFormat&);
    HRESULT Prepare(IFilterGraph*,
                    IPin*,
                    IMediaSample*,
                    const MediaFormat&,
                    REFERENCE_TIME,
                    ID3D11Device*,
                    Microsoft::WRL::ComPtr<IMediaSample>&);
    // Profile 5/8 RPU and HDR10+ for the picture at start, read from the local
    // file in one pass when the decoder attaches none; a null output is not
    // wanted. S_OK fills decoder-style side data.
    HRESULT FileMetadata(IFilterGraph*,
                         IPin*,
                         REFERENCE_TIME start,
                         REFERENCE_TIME segment,
                         std::vector<BYTE>* dovi,
                         std::vector<BYTE>* hdr10Plus);
    StaticHdr StaticHdrInfo() const;
    HRESULT SetDevice(ID3D11Device*, HANDLE);
    void Cancel();
    void Resume();
    void ResetTimeline();
    void RefreshSource(IFilterGraph*, IPin*);
    void Disconnect();
    bool Active() const;
    bool ShouldProcess() const;
    DolbyVisionSource SourceInfo() const;
};
