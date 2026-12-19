#pragma once
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#pragma comment(lib,"mfplat.lib")
#pragma comment(lib,"mfreadwrite.lib")
#pragma comment(lib,"mfuuid.lib")
#pragma comment(lib,"ole32.lib")
using Microsoft::WRL::ComPtr;
void checkMF(HRESULT r){
    if(FAILED(r)){ostringstream msg;msg<<"Media Foundation error "<<hex<<unsigned(r);throw runtime_error(msg.str());}
}
void movie(){
    checkMF(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
    checkMF(MFStartup(MF_VERSION));
    const int fps=30,frames=180;
    w=min(w,928)&~15;h=min(h,800)&~15;
    const DWORD bytes=w*h*4;
    const wchar_t* path=L"build/wind.mp4";
    {
        ComPtr<IMFSinkWriter> encoder;
        checkMF(MFCreateSinkWriterFromURL(path,nullptr,nullptr,&encoder));
        ComPtr<IMFMediaType> video,input;
        auto describe=[&](IMFMediaType* m,REFGUID codec){
            checkMF(m->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video));
            checkMF(m->SetGUID(MF_MT_SUBTYPE,codec));
            checkMF(m->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive));
            checkMF(MFSetAttributeSize(m,MF_MT_FRAME_SIZE,w,h));
            checkMF(MFSetAttributeRatio(m,MF_MT_FRAME_RATE,fps,1));
            checkMF(MFSetAttributeRatio(m,MF_MT_PIXEL_ASPECT_RATIO,1,1));
        };
        checkMF(MFCreateMediaType(&video));describe(video.Get(),MFVideoFormat_H264);
        checkMF(video->SetUINT32(MF_MT_AVG_BITRATE,12000000));
        DWORD stream;
        checkMF(encoder->AddStream(video.Get(),&stream));
        checkMF(MFCreateMediaType(&input));describe(input.Get(),MFVideoFormat_RGB32);
        checkMF(input->SetUINT32(MF_MT_DEFAULT_STRIDE,UINT32(-4*w)));
        checkMF(encoder->SetInputMediaType(stream,input.Get(),nullptr));
        checkMF(encoder->BeginWriting());
        preset(4);param[0]=.173f;
        for(int i=0;i<frames;i++){
            if(i)fabric.advance(1.f/fps);
            render(false,L"",false);
            ComPtr<IMFMediaBuffer> pixels;
            checkMF(MFCreateMemoryBuffer(bytes,&pixels));BYTE* rgb=nullptr;
            checkMF(pixels->Lock(&rgb,nullptr,nullptr));
            glReadPixels(0,0,w,h,0x80E1,GL_UNSIGNED_BYTE,rgb);
            checkMF(pixels->Unlock());checkMF(pixels->SetCurrentLength(bytes));
            ComPtr<IMFSample> sample;
            checkMF(MFCreateSample(&sample));checkMF(sample->AddBuffer(pixels.Get()));
            checkMF(sample->SetSampleTime(i*10000000LL/fps));
            checkMF(sample->SetSampleDuration((i+1)*10000000LL/fps-i*10000000LL/fps));
            checkMF(encoder->WriteSample(stream,sample.Get()));
        }
        checkMF(encoder->Finalize());
    }
    // Decode the encoded stream for a frame count and orientation check.
    {
        ComPtr<IMFAttributes> attr;
        checkMF(MFCreateAttributes(&attr,1));
        checkMF(attr->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING,TRUE));
        ComPtr<IMFSourceReader> decoder;
        checkMF(MFCreateSourceReaderFromURL(path,attr.Get(),&decoder));
        ComPtr<IMFMediaType> rgb;
        checkMF(MFCreateMediaType(&rgb));
        checkMF(rgb->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video));
        checkMF(rgb->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_RGB32));
        const DWORD stream=MF_SOURCE_READER_FIRST_VIDEO_STREAM;
        checkMF(decoder->SetCurrentMediaType(stream,nullptr,rgb.Get()));
        int count=0;
        for(;;){
            ComPtr<IMFSample> sample;DWORD flags;
            checkMF(decoder->ReadSample(stream,0,nullptr,&flags,nullptr,&sample));
            if(flags&MF_SOURCE_READERF_ENDOFSTREAM)break;
            if(!sample)continue;
            if(count==43){
                ComPtr<IMFMediaBuffer> buffer;
                checkMF(sample->ConvertToContiguousBuffer(&buffer));
                ComPtr<IMFMediaType> decoded;
                checkMF(decoder->GetCurrentMediaType(stream,&decoded));
                UINT32 stride=UINT32(-4*w);
                decoded->GetUINT32(MF_MT_DEFAULT_STRIDE,&stride);
                BYTE* row;DWORD length;
                checkMF(buffer->Lock(&row,nullptr,&length));
                LONG step=LONG(stride);
                if(length<DWORD(abs(step)*h))throw runtime_error("Unexpected stride");
                if(step<0)row-=step*(h-1);
                {gp::Bitmap preview(w,h,step,PixelFormat32bppRGB,row);
                 CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
                 preview.Save(L"build/decoded.png",&png);}
                buffer->Unlock();
            }
            count++;
        }
        ofstream("build/movie.txt")<<count<<" frames decoded at "<<fps<<" fps, "<<w<<"x"<<h<<endl;
        if(count!=frames)throw runtime_error("Frame count mismatch");
    }
    MFShutdown();CoUninitialize();
}
