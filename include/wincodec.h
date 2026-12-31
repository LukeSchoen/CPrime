// Minimal Windows Imaging Component declarations for C and C++ consumers.
// The layouts and interface order match the Windows x64 SDK; only the
// interfaces and methods used by CPrime programs are exposed here.
#ifndef CPRIME_WINCODEC_H
#define CPRIME_WINCODEC_H

#include <windows.h>
#include <guiddef.h>

#ifndef STDMETHODCALLTYPE
#define STDMETHODCALLTYPE WINAPI
#endif
#ifndef RPC_E_CHANGED_MODE
#define RPC_E_CHANGED_MODE ((HRESULT)0x80010106L)
#endif
#ifndef GENERIC_READ
#define GENERIC_READ 0x80000000UL
#endif

#ifdef __cplusplus
#include <objbase.h>
#include <combaseapi.h>
#ifndef COINIT_MULTITHREADED
#define COINIT_MULTITHREADED 0x0
#endif
typedef const GUID& REFWICPixelFormatGUID;
#else
#ifndef COINIT_MULTITHREADED
#define COINIT_MULTITHREADED 0x0
#endif
#ifndef CLSCTX_INPROC_SERVER
#define CLSCTX_INPROC_SERVER 0x1
#endif
typedef struct IUnknown IUnknown;
typedef IUnknown *LPUNKNOWN;
typedef const GUID *REFWICPixelFormatGUID;
HRESULT CoInitializeEx(void *reserved, DWORD concurrency);
void CoUninitialize(void);
HRESULT CoCreateInstance(REFCLSID clsid, LPUNKNOWN outer, DWORD context,
                         REFIID iid, void **object);
#endif

typedef GUID WICPixelFormatGUID;

typedef struct WICRect {
  int X;
  int Y;
  int Width;
  int Height;
} WICRect;

typedef enum WICDecodeOptions {
  WICDecodeMetadataCacheOnDemand = 0,
  WICDecodeMetadataCacheOnLoad = 1
} WICDecodeOptions;

typedef enum WICBitmapDitherType {
  WICBitmapDitherTypeNone = 0
} WICBitmapDitherType;

typedef enum WICBitmapPaletteType {
  WICBitmapPaletteTypeCustom = 0
} WICBitmapPaletteType;

typedef enum WICBitmapCreateCacheOption {
  WICBitmapNoCache = 0,
  WICBitmapCacheOnDemand = 1,
  WICBitmapCacheOnLoad = 2
} WICBitmapCreateCacheOption;

typedef enum WICBitmapAlphaChannelOption {
  WICBitmapUseAlpha = 0,
  WICBitmapUsePremultipliedAlpha = 1,
  WICBitmapIgnoreAlpha = 2
} WICBitmapAlphaChannelOption;

typedef struct IWICBitmapSource IWICBitmapSource;
typedef struct IWICBitmapDecoder IWICBitmapDecoder;
typedef struct IWICBitmapFrameDecode IWICBitmapFrameDecode;
typedef struct IWICFormatConverter IWICFormatConverter;
typedef struct IWICImagingFactory IWICImagingFactory;
typedef struct IWICPalette IWICPalette;
#ifdef __cplusplus
typedef struct IStream IStream;
#else
typedef void IStream;
#endif

static const CLSID CLSID_WICImagingFactory =
  {0xcacaf262, 0x9370, 0x4615, {0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a}};
static const IID IID_IWICImagingFactory =
  {0xec5ec8a9, 0xc395, 0x4314, {0x9c, 0x77, 0x54, 0xd7, 0xa9, 0x35, 0xff, 0x70}};
static const WICPixelFormatGUID GUID_WICPixelFormat32bppPBGRA =
  {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x10}};
static const WICPixelFormatGUID GUID_WICPixelFormat32bppRGBA =
  {0xf5c7ad2d, 0x6a8d, 0x43dd, {0xa7, 0xa8, 0xa2, 0x99, 0x35, 0x26, 0x1a, 0xe9}};

typedef struct IWICBitmapSourceVtbl {
  HRESULT (STDMETHODCALLTYPE *QueryInterface)(IWICBitmapSource*, REFIID, void**);
  ULONG (STDMETHODCALLTYPE *AddRef)(IWICBitmapSource*);
  ULONG (STDMETHODCALLTYPE *Release)(IWICBitmapSource*);
  HRESULT (STDMETHODCALLTYPE *GetSize)(IWICBitmapSource*, UINT*, UINT*);
  HRESULT (STDMETHODCALLTYPE *GetPixelFormat)(IWICBitmapSource*, WICPixelFormatGUID*);
  HRESULT (STDMETHODCALLTYPE *GetResolution)(IWICBitmapSource*, double*, double*);
  HRESULT (STDMETHODCALLTYPE *CopyPalette)(IWICBitmapSource*, IWICPalette*);
  HRESULT (STDMETHODCALLTYPE *CopyPixels)(IWICBitmapSource*, const WICRect*,
                                         UINT, UINT, BYTE*);
} IWICBitmapSourceVtbl;

struct IWICBitmapSource {
  const IWICBitmapSourceVtbl *lpVtbl;
};

typedef struct IWICBitmapDecoderVtbl {
  HRESULT (STDMETHODCALLTYPE *QueryInterface)(IWICBitmapDecoder*, REFIID, void**);
  ULONG (STDMETHODCALLTYPE *AddRef)(IWICBitmapDecoder*);
  ULONG (STDMETHODCALLTYPE *Release)(IWICBitmapDecoder*);
  HRESULT (STDMETHODCALLTYPE *QueryCapability)(IWICBitmapDecoder*, IStream*, DWORD*);
  HRESULT (STDMETHODCALLTYPE *Initialize)(IWICBitmapDecoder*, IStream*, WICDecodeOptions);
  HRESULT (STDMETHODCALLTYPE *GetContainerFormat)(IWICBitmapDecoder*, GUID*);
  HRESULT (STDMETHODCALLTYPE *GetDecoderInfo)(IWICBitmapDecoder*, void**);
  HRESULT (STDMETHODCALLTYPE *CopyPalette)(IWICBitmapDecoder*, IWICPalette*);
  HRESULT (STDMETHODCALLTYPE *GetMetadataQueryReader)(IWICBitmapDecoder*, void**);
  HRESULT (STDMETHODCALLTYPE *GetPreview)(IWICBitmapDecoder*, IWICBitmapSource**);
  HRESULT (STDMETHODCALLTYPE *GetColorContexts)(IWICBitmapDecoder*, UINT, void**, UINT*);
  HRESULT (STDMETHODCALLTYPE *GetThumbnail)(IWICBitmapDecoder*, IWICBitmapSource**);
  HRESULT (STDMETHODCALLTYPE *GetFrameCount)(IWICBitmapDecoder*, UINT*);
  HRESULT (STDMETHODCALLTYPE *GetFrame)(IWICBitmapDecoder*, UINT,
                                      IWICBitmapFrameDecode**);
} IWICBitmapDecoderVtbl;

struct IWICBitmapDecoder {
  const IWICBitmapDecoderVtbl *lpVtbl;
};

typedef struct IWICBitmapFrameDecodeVtbl {
  HRESULT (STDMETHODCALLTYPE *QueryInterface)(IWICBitmapFrameDecode*, REFIID, void**);
  ULONG (STDMETHODCALLTYPE *AddRef)(IWICBitmapFrameDecode*);
  ULONG (STDMETHODCALLTYPE *Release)(IWICBitmapFrameDecode*);
  HRESULT (STDMETHODCALLTYPE *GetSize)(IWICBitmapFrameDecode*, UINT*, UINT*);
  HRESULT (STDMETHODCALLTYPE *GetPixelFormat)(IWICBitmapFrameDecode*, WICPixelFormatGUID*);
  HRESULT (STDMETHODCALLTYPE *GetResolution)(IWICBitmapFrameDecode*, double*, double*);
  HRESULT (STDMETHODCALLTYPE *CopyPalette)(IWICBitmapFrameDecode*, IWICPalette*);
  HRESULT (STDMETHODCALLTYPE *CopyPixels)(IWICBitmapFrameDecode*, const WICRect*,
                                         UINT, UINT, BYTE*);
  HRESULT (STDMETHODCALLTYPE *GetMetadataQueryReader)(IWICBitmapFrameDecode*, void**);
  HRESULT (STDMETHODCALLTYPE *GetColorContexts)(IWICBitmapFrameDecode*, UINT, void**, UINT*);
  HRESULT (STDMETHODCALLTYPE *GetThumbnail)(IWICBitmapFrameDecode*, IWICBitmapSource**);
} IWICBitmapFrameDecodeVtbl;

struct IWICBitmapFrameDecode {
  const IWICBitmapFrameDecodeVtbl *lpVtbl;
};

typedef struct IWICFormatConverterVtbl {
  HRESULT (STDMETHODCALLTYPE *QueryInterface)(IWICFormatConverter*, REFIID, void**);
  ULONG (STDMETHODCALLTYPE *AddRef)(IWICFormatConverter*);
  ULONG (STDMETHODCALLTYPE *Release)(IWICFormatConverter*);
  HRESULT (STDMETHODCALLTYPE *GetSize)(IWICFormatConverter*, UINT*, UINT*);
  HRESULT (STDMETHODCALLTYPE *GetPixelFormat)(IWICFormatConverter*, WICPixelFormatGUID*);
  HRESULT (STDMETHODCALLTYPE *GetResolution)(IWICFormatConverter*, double*, double*);
  HRESULT (STDMETHODCALLTYPE *CopyPalette)(IWICFormatConverter*, IWICPalette*);
  HRESULT (STDMETHODCALLTYPE *CopyPixels)(IWICFormatConverter*, const WICRect*,
                                         UINT, UINT, BYTE*);
  HRESULT (STDMETHODCALLTYPE *Initialize)(IWICFormatConverter*, IWICBitmapSource*,
                                         REFWICPixelFormatGUID, WICBitmapDitherType,
                                         IWICPalette*, double, WICBitmapPaletteType);
  HRESULT (STDMETHODCALLTYPE *CanConvert)(IWICFormatConverter*,
                                         REFWICPixelFormatGUID, REFWICPixelFormatGUID, BOOL*);
} IWICFormatConverterVtbl;

struct IWICFormatConverter {
  const IWICFormatConverterVtbl *lpVtbl;
};

typedef struct IWICImagingFactoryVtbl {
  HRESULT (STDMETHODCALLTYPE *QueryInterface)(IWICImagingFactory*, REFIID, void**);
  ULONG (STDMETHODCALLTYPE *AddRef)(IWICImagingFactory*);
  ULONG (STDMETHODCALLTYPE *Release)(IWICImagingFactory*);
  HRESULT (STDMETHODCALLTYPE *CreateDecoderFromFilename)(
      IWICImagingFactory*, LPCWSTR, const GUID*, DWORD, WICDecodeOptions,
      IWICBitmapDecoder**);
  HRESULT (STDMETHODCALLTYPE *CreateDecoderFromStream)(
      IWICImagingFactory*, IStream*, const GUID*, WICDecodeOptions,
      IWICBitmapDecoder**);
  HRESULT (STDMETHODCALLTYPE *CreateDecoderFromFileHandle)(
      IWICImagingFactory*, ULONG_PTR, const GUID*, WICDecodeOptions,
      IWICBitmapDecoder**);
  HRESULT (STDMETHODCALLTYPE *CreateComponentInfo)(IWICImagingFactory*, REFCLSID, void**);
  HRESULT (STDMETHODCALLTYPE *CreateDecoder)(IWICImagingFactory*, REFGUID,
                                            const GUID*, IWICBitmapDecoder**);
  HRESULT (STDMETHODCALLTYPE *CreateEncoder)(IWICImagingFactory*, REFGUID,
                                            const GUID*, void**);
  HRESULT (STDMETHODCALLTYPE *CreatePalette)(IWICImagingFactory*, IWICPalette**);
  HRESULT (STDMETHODCALLTYPE *CreateFormatConverter)(IWICImagingFactory*,
                                                     IWICFormatConverter**);
  HRESULT (STDMETHODCALLTYPE *CreateBitmapScaler)(IWICImagingFactory*, void**);
  HRESULT (STDMETHODCALLTYPE *CreateBitmapClipper)(IWICImagingFactory*, void**);
  HRESULT (STDMETHODCALLTYPE *CreateBitmapFlipRotator)(IWICImagingFactory*, void**);
  HRESULT (STDMETHODCALLTYPE *CreateStream)(IWICImagingFactory*, void**);
  HRESULT (STDMETHODCALLTYPE *CreateColorContext)(IWICImagingFactory*, void**);
  HRESULT (STDMETHODCALLTYPE *CreateColorTransformer)(IWICImagingFactory*, void**);
  HRESULT (STDMETHODCALLTYPE *CreateBitmap)(IWICImagingFactory*, UINT, UINT,
                                           REFWICPixelFormatGUID,
                                           WICBitmapCreateCacheOption, void**);
  HRESULT (STDMETHODCALLTYPE *CreateBitmapFromSource)(IWICImagingFactory*,
                                                     IWICBitmapSource*,
                                                     WICBitmapCreateCacheOption, void**);
  HRESULT (STDMETHODCALLTYPE *CreateBitmapFromSourceRect)(
      IWICImagingFactory*, IWICBitmapSource*, UINT, UINT, UINT, UINT, void**);
  HRESULT (STDMETHODCALLTYPE *CreateBitmapFromMemory)(
      IWICImagingFactory*, UINT, UINT, REFWICPixelFormatGUID, UINT, UINT, BYTE*, void**);
  HRESULT (STDMETHODCALLTYPE *CreateBitmapFromHBITMAP)(
      IWICImagingFactory*, HBITMAP, HPALETTE, WICBitmapAlphaChannelOption, void**);
  HRESULT (STDMETHODCALLTYPE *CreateBitmapFromHICON)(IWICImagingFactory*, HICON, void**);
  HRESULT (STDMETHODCALLTYPE *CreateComponentEnumerator)(
      IWICImagingFactory*, DWORD, DWORD, void**);
  HRESULT (STDMETHODCALLTYPE *CreateFastMetadataEncoderFromDecoder)(
      IWICImagingFactory*, IWICBitmapDecoder*, void**);
  HRESULT (STDMETHODCALLTYPE *CreateFastMetadataEncoderFromFrameDecode)(
      IWICImagingFactory*, IWICBitmapFrameDecode*, void**);
  HRESULT (STDMETHODCALLTYPE *CreateQueryWriter)(IWICImagingFactory*, REFGUID,
                                                const GUID*, void**);
  HRESULT (STDMETHODCALLTYPE *CreateQueryWriterFromReader)(
      IWICImagingFactory*, void**, const GUID*, void**);
} IWICImagingFactoryVtbl;

struct IWICImagingFactory {
  const IWICImagingFactoryVtbl *lpVtbl;
};

#endif
