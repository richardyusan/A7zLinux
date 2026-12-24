// CompressCallLinux.cpp : Linux version of 7zip/UI/Common/CompressCall.cpp
// It starts 7zG with a vector of arguments, so there is no quoting of names.

#include "../Common/StdAfx.h"

#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>

#include "../Common/IntToString.h"
#include "../Common/StringConvert.h"

#include "../Windows/DLL.h"
#include "../Windows/ErrorMsg.h"
#include "../Windows/FileDir.h"
#include "../Windows/FileName.h"
#include "../Windows/ProcessUtils.h"

#include "../7zip/UI/Common/CompressCall.h"

using namespace NWindows;
using namespace NFile;

#define MY_TRY_BEGIN try {

#define MY_TRY_FINISH } \
  catch(...) { ErrorMessageHRESULT(E_FAIL); return E_FAIL; }

#define MY_TRY_FINISH_VOID } \
  catch(...) { ErrorMessageHRESULT(E_FAIL); }

extern HWND g_HWND;

UString GetQuotedString(const UString &s)
{
  UString s2 ('\"');
  s2 += s;
  s2.Add_Char('\"');
  return s2;
}

static void ErrorMessageHRESULT(HRESULT res, LPCWSTR s = NULL)
{
  UString s2 = NError::MyFormatMessage(res);
  if (s)
  {
    s2.Add_LF();
    s2 += s;
  }
  MessageBoxW(g_HWND, s2, L"7-Zip", MB_ICONERROR | MB_OK);
}

/*
  mapFile: 7zG deletes that file after reading.
  So if (waitFinish == false), we don't wait 7zG.
  If 7zG was not started, we delete that file here.
*/

static HRESULT Call7zGui(const UStringVector &params, bool waitFinish, const FString &mapFile)
{
  UString imageName = fs2us(NDLL::GetModuleDirPrefix());
  imageName += "7zG";

  CProcess process;
  const WRes wres = process.Create(imageName, params, NULL);
  if (wres != 0)
  {
    if (!mapFile.IsEmpty())
      NDir::DeleteFileAlways(mapFile);
    const HRESULT hres = HRESULT_FROM_WIN32(wres);
    ErrorMessageHRESULT(hres, imageName);
    return hres;
  }
  if (waitFinish)
    process.Wait();
  return S_OK;
}

// it writes names to file that is readable only for current user.

static HRESULT CreateMap(const char *switchName, const UStringVector &names,
    FString &mapFile, UStringVector &params)
{
  AString data;
  FOR_VECTOR (i, names)
  {
    const FString name = us2fs(names[i]);
    // we can't add zero character to AString with operators
    data += name;
    data += '\n';
    data.ReplaceOneCharAtPos(data.Len() - 1, 0);
  }

  {
    const char *dir = getenv("XDG_RUNTIME_DIR");
    if (!dir || dir[0] != '/' || access(dir, W_OK | X_OK) != 0)
      dir = "/tmp";
    mapFile = dir;
  }
  NName::NormalizeDirPathPrefix(mapFile);
  mapFile += "7zMap-XXXXXX";
  const unsigned len = mapFile.Len();
  const int fd = mkostemp(mapFile.GetBuf(len), O_CLOEXEC); // file mode is 0600
  mapFile.ReleaseBuf_SetEnd(len);
  if (fd == -1)
  {
    mapFile.Empty();
    return GetLastError_noZero_HRESULT();
  }
  size_t pos = 0;
  while (pos != data.Len())
  {
    const ssize_t num = write(fd, data.Ptr((unsigned)pos), data.Len() - pos);
    if (num <= 0)
    {
      if (num < 0 && errno == EINTR)
        continue;
      const HRESULT hres = GetLastError_noZero_HRESULT();
      close(fd);
      NDir::DeleteFileAlways(mapFile);
      return hres;
    }
    pos += (size_t)num;
  }
  close(fd);

  UString s (switchName);
  s += fs2us(mapFile);
  params.Add(s);
  return S_OK;
}

HRESULT CompressFiles(
    const UString &arcPathPrefix,
    const UString &arcName,
    const UString &arcType,
    bool addExtension,
    const UStringVector &names,
    bool email, bool showDialog, bool waitFinish)
{
  MY_TRY_BEGIN
  UStringVector params;
  params.Add(UString("a"));

  FString mapFile;
  RINOK(CreateMap("-i#", names, mapFile, params))

  if (!arcType.IsEmpty())
    params.Add(UString("-t") + arcType);
  if (email)
    params.Add(UString("-seml."));
  if (showDialog)
    params.Add(UString("-ad"));
  if (arcName.IsEmpty())
    params.Add(UString("-an"));
  params.Add(UString(addExtension ? "-saa" : "-sae"));
  params.Add(UString("--"));
  if (!arcName.IsEmpty())
    params.Add(arcPathPrefix + arcName);

  return Call7zGui(params, waitFinish, mapFile);
  MY_TRY_FINISH
}

static void ExtractGroupCommand(const UStringVector &arcPaths, UStringVector &params, bool isHash)
{
  if (!isHash)
    params.Add(UString("-an"));
  FString mapFile;
  const HRESULT result = CreateMap(isHash ? "-i#" : "-ai#", arcPaths, mapFile, params);
  if (result == S_OK)
    Call7zGui(params, false, mapFile);
  else
    ErrorMessageHRESULT(result);
}

void ExtractArchives(const UStringVector &arcPaths, const UString &outFolder, bool showDialog, bool elimDup, UInt32 writeZone)
{
  MY_TRY_BEGIN
  UNUSED_VAR(writeZone) // there is no Zone.Identifier stream in Linux
  UStringVector params;
  params.Add(UString("x"));
  if (!outFolder.IsEmpty())
    params.Add(UString("-o") + outFolder);
  if (elimDup)
    params.Add(UString("-spe"));
  if (showDialog)
    params.Add(UString("-ad"));
  ExtractGroupCommand(arcPaths, params, false);
  MY_TRY_FINISH_VOID
}

void TestArchives(const UStringVector &arcPaths, bool hashMode)
{
  MY_TRY_BEGIN
  UStringVector params;
  params.Add(UString("t"));
  if (hashMode)
    params.Add(UString("-thash"));
  ExtractGroupCommand(arcPaths, params, false);
  MY_TRY_FINISH_VOID
}

void CalcChecksum(const UStringVector &paths,
    const UString &methodName,
    const UString &arcPathPrefix,
    const UString &arcFileName)
{
  MY_TRY_BEGIN
  if (!arcFileName.IsEmpty())
  {
    CompressFiles(arcPathPrefix, arcFileName, UString("hash"),
        false, // addExtension,
        paths,
        false, // email,
        false, // showDialog,
        false  // waitFinish
        );
    return;
  }
  UStringVector params;
  params.Add(UString("h"));
  if (!methodName.IsEmpty())
    params.Add(UString("-scrc") + methodName);
  ExtractGroupCommand(paths, params, true);
  MY_TRY_FINISH_VOID
}

void Benchmark(bool totalMode)
{
  MY_TRY_BEGIN
  UStringVector params;
  params.Add(UString("b"));
  if (totalMode)
    params.Add(UString("-mm=*"));
  Call7zGui(params, false, FString());
  MY_TRY_FINISH_VOID
}
