// CPrime's minimal XmlLite bridge.  The layouts match the Windows SDK's
// IXmlReader vtable and cover the reader surface used by native build tools.
#ifndef CPRIME_XMLLITE_H
#define CPRIME_XMLLITE_H

#include <windows.h>
#include <objidl.h>

typedef enum XmlNodeType {
  XmlNodeType_None = 0,
  XmlNodeType_Element = 1,
  XmlNodeType_Attribute = 2,
  XmlNodeType_Text = 3,
  XmlNodeType_CDATA = 4,
  XmlNodeType_ProcessingInstruction = 7,
  XmlNodeType_Comment = 8,
  XmlNodeType_DocumentType = 10,
  XmlNodeType_Whitespace = 13,
  XmlNodeType_EndElement = 15,
  XmlNodeType_XmlDeclaration = 17
} XmlNodeType;

typedef enum DtdProcessing {
  DtdProcessing_Prohibit = 0,
  DtdProcessing_Parse = 1
} DtdProcessing;

typedef enum XmlReaderProperty {
  XmlReaderProperty_MultiLanguage = 0,
  XmlReaderProperty_ConformanceLevel = 1,
  XmlReaderProperty_RandomAccess = 2,
  XmlReaderProperty_XmlResolver = 3,
  XmlReaderProperty_DtdProcessing = 4,
  XmlReaderProperty_ReadState = 5,
  XmlReaderProperty_MaxElementDepth = 6,
  XmlReaderProperty_MaxEntityExpansion = 7
} XmlReaderProperty;

typedef struct IXmlReader IXmlReader;
typedef struct IXmlReaderVtbl {
  HRESULT (STDMETHODCALLTYPE *QueryInterface)(IXmlReader*, const IID*, void**);
  ULONG (STDMETHODCALLTYPE *AddRef)(IXmlReader*);
  ULONG (STDMETHODCALLTYPE *Release)(IXmlReader*);
  HRESULT (STDMETHODCALLTYPE *SetInput)(IXmlReader*, IUnknown*);
  HRESULT (STDMETHODCALLTYPE *GetProperty)(IXmlReader*, UINT, LONG_PTR*);
  HRESULT (STDMETHODCALLTYPE *SetProperty)(IXmlReader*, UINT, LONG_PTR);
  HRESULT (STDMETHODCALLTYPE *Read)(IXmlReader*, XmlNodeType*);
  HRESULT (STDMETHODCALLTYPE *GetNodeType)(IXmlReader*, XmlNodeType*);
  HRESULT (STDMETHODCALLTYPE *MoveToFirstAttribute)(IXmlReader*);
  HRESULT (STDMETHODCALLTYPE *MoveToNextAttribute)(IXmlReader*);
  HRESULT (STDMETHODCALLTYPE *MoveToAttributeByName)(IXmlReader*, LPCWSTR, LPCWSTR);
  HRESULT (STDMETHODCALLTYPE *MoveToElement)(IXmlReader*);
  HRESULT (STDMETHODCALLTYPE *GetQualifiedName)(IXmlReader*, LPCWSTR*, UINT*);
  HRESULT (STDMETHODCALLTYPE *GetNamespaceUri)(IXmlReader*, LPCWSTR*, UINT*);
  HRESULT (STDMETHODCALLTYPE *GetLocalName)(IXmlReader*, LPCWSTR*, UINT*);
  HRESULT (STDMETHODCALLTYPE *GetPrefix)(IXmlReader*, LPCWSTR*, UINT*);
  HRESULT (STDMETHODCALLTYPE *GetValue)(IXmlReader*, LPCWSTR*, UINT*);
  HRESULT (STDMETHODCALLTYPE *ReadValueChunk)(IXmlReader*, WCHAR*, UINT, UINT*);
  HRESULT (STDMETHODCALLTYPE *GetBaseUri)(IXmlReader*, LPCWSTR*, UINT*);
  BOOL (STDMETHODCALLTYPE *IsDefault)(IXmlReader*);
  BOOL (STDMETHODCALLTYPE *IsEmptyElement)(IXmlReader*);
  HRESULT (STDMETHODCALLTYPE *GetLineNumber)(IXmlReader*, UINT*);
  HRESULT (STDMETHODCALLTYPE *GetLinePosition)(IXmlReader*, UINT*);
  HRESULT (STDMETHODCALLTYPE *GetAttributeCount)(IXmlReader*, UINT*);
  HRESULT (STDMETHODCALLTYPE *GetDepth)(IXmlReader*, UINT*);
  BOOL (STDMETHODCALLTYPE *IsEOF)(IXmlReader*);
} IXmlReaderVtbl;

struct IXmlReader {
  const IXmlReaderVtbl *lpVtbl;
};

static const IID IID_IXmlReader =
  {0x7279fc81, 0x709d, 0x4095, {0xb6, 0x3d, 0x69, 0xfe, 0x4b, 0x0d, 0x90, 0x30}};

#define IXmlReader_QueryInterface(This, iid, object) \
  ((This)->lpVtbl->QueryInterface((This), (iid), (object)))
#define IXmlReader_AddRef(This) ((This)->lpVtbl->AddRef(This))
#define IXmlReader_Release(This) ((This)->lpVtbl->Release(This))
#define IXmlReader_SetInput(This, input) ((This)->lpVtbl->SetInput((This), (input)))
#define IXmlReader_GetProperty(This, property, value) \
  ((This)->lpVtbl->GetProperty((This), (property), (value)))
#define IXmlReader_SetProperty(This, property, value) \
  ((This)->lpVtbl->SetProperty((This), (property), (value)))
#define IXmlReader_Read(This, node_type) ((This)->lpVtbl->Read((This), (node_type)))
#define IXmlReader_GetNodeType(This, node_type) \
  ((This)->lpVtbl->GetNodeType((This), (node_type)))
#define IXmlReader_MoveToFirstAttribute(This) \
  ((This)->lpVtbl->MoveToFirstAttribute(This))
#define IXmlReader_MoveToNextAttribute(This) \
  ((This)->lpVtbl->MoveToNextAttribute(This))
#define IXmlReader_MoveToAttributeByName(This, local_name, namespace_uri) \
  ((This)->lpVtbl->MoveToAttributeByName((This), (local_name), (namespace_uri)))
#define IXmlReader_MoveToElement(This) ((This)->lpVtbl->MoveToElement(This))
#define IXmlReader_GetQualifiedName(This, name, length) \
  ((This)->lpVtbl->GetQualifiedName((This), (name), (length)))
#define IXmlReader_GetNamespaceUri(This, uri, length) \
  ((This)->lpVtbl->GetNamespaceUri((This), (uri), (length)))
#define IXmlReader_GetLocalName(This, name, length) \
  ((This)->lpVtbl->GetLocalName((This), (name), (length)))
#define IXmlReader_GetPrefix(This, prefix, length) \
  ((This)->lpVtbl->GetPrefix((This), (prefix), (length)))
#define IXmlReader_GetValue(This, value, length) \
  ((This)->lpVtbl->GetValue((This), (value), (length)))
#define IXmlReader_ReadValueChunk(This, buffer, size, read) \
  ((This)->lpVtbl->ReadValueChunk((This), (buffer), (size), (read)))
#define IXmlReader_GetBaseUri(This, uri, length) \
  ((This)->lpVtbl->GetBaseUri((This), (uri), (length)))
#define IXmlReader_IsDefault(This) ((This)->lpVtbl->IsDefault(This))
#define IXmlReader_IsEmptyElement(This) ((This)->lpVtbl->IsEmptyElement(This))
#define IXmlReader_GetLineNumber(This, number) \
  ((This)->lpVtbl->GetLineNumber((This), (number)))
#define IXmlReader_GetLinePosition(This, position) \
  ((This)->lpVtbl->GetLinePosition((This), (position)))
#define IXmlReader_GetAttributeCount(This, count) \
  ((This)->lpVtbl->GetAttributeCount((This), (count)))
#define IXmlReader_GetDepth(This, depth) ((This)->lpVtbl->GetDepth((This), (depth)))
#define IXmlReader_IsEOF(This) ((This)->lpVtbl->IsEOF(This))

extern "C" HRESULT WINAPI CreateXmlReader(const IID *iid, void **object,
                                          void *allocator);

#endif
