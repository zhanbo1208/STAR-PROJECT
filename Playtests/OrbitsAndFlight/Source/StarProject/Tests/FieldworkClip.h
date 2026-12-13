#pragma once
#include "CoreMinimal.h"
#include "HAL/PlatformProcess.h"

#if WITH_DEV_AUTOMATION_TESTS
struct FFieldworkClip
{
    FProcHandle Process;
    void* In=nullptr;
    int32 Count=0;

    bool Begin(const FString& Encoder,const FString& File,int32 Width,int32 Height)
    {
        void* ChildIn=nullptr;
        if(!FPlatformProcess::CreatePipe(ChildIn,In,true))return false;
        const FString Args=FString::Printf(TEXT("-nostdin -hide_banner -loglevel error -y -f rawvideo -pixel_format bgra -video_size %dx%d -framerate 24 -i pipe:0 -an -vcodec libx264 -threads 3 -preset veryfast -crf 16 -pix_fmt yuv420p -movflags +faststart \"%s\""),Width,Height,*File);
        Process=FPlatformProcess::CreateProc(*Encoder,*Args,false,true,true,nullptr,0,nullptr,nullptr,ChildIn);
        FPlatformProcess::ClosePipe(ChildIn,nullptr);
        Count=0;
        return Process.IsValid();
    }
    bool Push(const TArray<FColor>& Image)
    {
        int32 Progress=0,Bytes=Image.Num()*sizeof(FColor);
        while(Progress<Bytes)
        {
            int32 Written=0;
            if(!FPlatformProcess::WritePipe(In,reinterpret_cast<const uint8*>(Image.GetData())+Progress,Bytes-Progress,&Written) || Written<=0)return false;
            Progress+=Written;
        }
        ++Count;
        return true;
    }
    bool Finish()
    {
        if(In){ FPlatformProcess::ClosePipe(nullptr,In);In=nullptr; }
        if(!Process.IsValid())return false;
        FPlatformProcess::WaitForProc(Process);
        int32 Code=-1;
        FPlatformProcess::GetProcReturnCode(Process,&Code);
        FPlatformProcess::CloseProc(Process);
        return Code==0;
    }
    ~FFieldworkClip(){if(In)Finish();}
};

#endif
