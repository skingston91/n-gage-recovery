// nglist.mdl: lists C: to E:\probe\clist.txt at boot and paints a short
// summary. C: is only read. Nothing is deleted or formatted.
#include <apmrec.h>
#include <apmstd.h>
#include <e32base.h>
#include <e32std.h>
#include <f32file.h>
#include <gdi.h>
#include <w32std.h>

const TInt KUidList = 0x0E4E5053;
const TInt KStartDelay = 3 * 1000000;
const TInt KShowLoops = 80;
const TInt KShowInterval = 250000;
const TInt KMaxLines = 12;
const TInt KLineLen = 28;
const TInt KMaxTop = 6;
const TInt KMaxDepth = 10;

_LIT(KProbeDir, "E:\\probe\\");
_LIT(KListFile, "E:\\probe\\clist.txt");

class CListRecognizer : public CApaDataRecognizerType
{
  public:
    CListRecognizer() : CApaDataRecognizerType(TUid::Uid(KUidList), CApaDataRecognizerType::ELow)
    {
        iCountDataTypes = 0;
    }
    TUint PreferredBufSize() { return 0; }
    TDataType SupportedDataTypeL(TInt /*aIndex*/) const { return TDataType(); }

  private:
    void DoRecognizeL(const TDesC & /*aName*/, const TDesC8 & /*aBuffer*/) { iConfidence = ENotRecognized; }
};

struct TTopFile
{
    TInt iSize;
    TFileName iName;
};

class TLister
{
  public:
    TLister() : iLineCount(0), iFiles(0), iDirs(0), iBytes(0), iTopCount(0), iLogOpen(EFalse) {}
    void Run();

  private:
    void AddLine(const TDesC &aLine);
    void Log(const TDesC &aLine);
    void Scan(const TDesC &aDir, TInt aDepth);
    void Remember(const TDesC &aName, TInt aSize);
    void Summarise();
    void ShowWindowL();
    void Paint(CBitmapContext &aGc, const TSize &aSize, const CFont *aFont);

    RFs iFs;
    RFile iLog;
    TBool iLogOpen;
    TBuf<KLineLen> iLines[KMaxLines];
    TInt iLineCount;
    TInt iFiles;
    TInt iDirs;
    TInt iBytes;
    TTopFile iTop[KMaxTop];
    TInt iTopCount;
};

void TLister::AddLine(const TDesC &aLine)
{
    if (iLineCount >= KMaxLines) {
        return;
    }
    iLines[iLineCount].Copy(aLine.Left(KLineLen));
    iLineCount++;
}

void TLister::Log(const TDesC &aLine)
{
    if (!iLogOpen) {
        return;
    }
    TBuf8<280> out;
    out.Copy(aLine.Left(278));
    out.Append(_L8("\r\n"));
    iLog.Write(out);
    iLog.Flush();
}

void TLister::Remember(const TDesC &aName, TInt aSize)
{
    TInt i = iTopCount;
    if (i == KMaxTop) {
        if (aSize <= iTop[KMaxTop - 1].iSize) {
            return;
        }
        i--;
    } else {
        iTopCount++;
    }
    while (i > 0 && iTop[i - 1].iSize < aSize) {
        iTop[i] = iTop[i - 1];
        i--;
    }
    iTop[i].iSize = aSize;
    iTop[i].iName = aName;
}

void TLister::Scan(const TDesC &aDir, TInt aDepth)
{
    if (aDepth > KMaxDepth) {
        return;
    }
    CDir *list = NULL;
    TFileName wild(aDir);
    wild.Append(_L("*"));
    TInt err = iFs.GetDir(wild, KEntryAttNormal | KEntryAttDir | KEntryAttHidden | KEntryAttSystem,
                          ESortNone, list);
    if (err != KErrNone) {
        TBuf<80> line;
        line.Format(_L("ERR %d %S"), err, &aDir);
        Log(line);
        return;
    }
    for (TInt i = 0; i < list->Count(); i++) {
        const TEntry &e = (*list)[i];
        TFileName path(aDir);
        if (path.Length() + e.iName.Length() + 1 > path.MaxLength()) {
            continue;
        }
        path.Append(e.iName);
        if (e.IsDir()) {
            iDirs++;
            path.Append(_L("\\"));
            TBuf<280> line;
            line.Format(_L("D %S"), &path);
            Log(line);
            Scan(path, aDepth + 1);
        } else {
            iFiles++;
            iBytes += e.iSize;
            TBuf<280> line;
            line.Format(_L("F %d %S"), e.iSize, &path);
            Log(line);
            Remember(path, e.iSize);
        }
    }
    delete list;
}

void TLister::Summarise()
{
    TVolumeInfo vi;
    TBuf<KLineLen> line;
    AddLine(_L("LIST done"));
    if (iFs.Volume(vi, EDriveC) == KErrNone) {
        line.Format(_L("C free %d"), (TInt)vi.iFree.Low());
        AddLine(line);
        line.Format(_L("C size %d"), (TInt)vi.iSize.Low());
        AddLine(line);
    }
    line.Format(_L("files %d"), iFiles);
    AddLine(line);
    line.Format(_L("dirs %d"), iDirs);
    AddLine(line);
    line.Format(_L("bytes %d"), iBytes);
    AddLine(line);
    for (TInt i = 0; i < iTopCount && iLineCount < KMaxLines; i++) {
        TPtrC name(iTop[i].iName);
        TInt slash = name.LocateReverse('\\');
        if (slash >= 0) {
            name.Set(name.Mid(slash + 1));
        }
        line.Format(_L("%d %S"), iTop[i].iSize, &name);
        AddLine(line);
    }
}

void TLister::Paint(CBitmapContext &aGc, const TSize &aSize, const CFont *aFont)
{
    aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
    aGc.SetBrushColor(KRgbBlack);
    aGc.SetPenColor(KRgbWhite);
    aGc.Clear();
    if (aFont) {
        aGc.UseFont(aFont);
    }
    TInt y = 16;
    for (TInt i = 0; i < iLineCount; i++) {
        aGc.DrawText(iLines[i], TPoint(4, y));
        y += 16;
        if (y > aSize.iHeight - 4) {
            break;
        }
    }
    aGc.DiscardFont();
}

void TLister::ShowWindowL()
{
    RWsSession ws;
    User::LeaveIfError(ws.Connect());
    CleanupClosePushL(ws);

    CWsScreenDevice *screen = new (ELeave) CWsScreenDevice(ws);
    CleanupStack::PushL(screen);
    User::LeaveIfError(screen->Construct());

    RWindowGroup group(ws);
    User::LeaveIfError(group.Construct(KUidList, ETrue));
    CleanupClosePushL(group);
    group.SetOrdinalPosition(0, 1000);
    group.AutoForeground(ETrue);

    RWindow window(ws);
    User::LeaveIfError(window.Construct(group, KUidList + 1));
    CleanupClosePushL(window);
    TSize size = screen->SizeInPixels();
    window.SetExtent(TPoint(0, 0), size);
    window.SetBackgroundColor(KRgbBlack);
    window.Activate();

    CWindowGc *gc = new (ELeave) CWindowGc(screen);
    CleanupStack::PushL(gc);
    User::LeaveIfError(gc->Construct());

    CFont *font = NULL;
    TFontSpec spec;
    spec.iHeight = 12;
    screen->GetNearestFontInPixels(font, spec);

    for (TInt i = 0; i < KShowLoops; i++) {
        window.BeginRedraw();
        gc->Activate(window);
        Paint(*gc, size, font);
        gc->Deactivate();
        window.EndRedraw();
        ws.Flush();
        User::After(KShowInterval);
    }

    if (font) {
        screen->ReleaseFont(font);
    }
    CleanupStack::PopAndDestroy(5);
}

void TLister::Run()
{
    User::After(KStartDelay);
    AddLine(_L("LIST start"));
    if (iFs.Connect() != KErrNone) {
        AddLine(_L("fs fail"));
        TRAPD(ignore, ShowWindowL());
        return;
    }
    iFs.MkDirAll(KProbeDir);
    if (iLog.Replace(iFs, KListFile, EFileWrite | EFileShareAny) == KErrNone) {
        iLogOpen = ETrue;
        Log(_L("clist start"));
    }
    Scan(_L("C:\\"), 0);
    Summarise();
    TBuf<80> tail;
    tail.Format(_L("files %d dirs %d bytes %d"), iFiles, iDirs, iBytes);
    Log(tail);
    if (iLogOpen) {
        iLog.Close();
        iLogOpen = EFalse;
    }
    iFs.Close();
    TRAPD(err, ShowWindowL());
    (void)err;
}

static TInt ListThread(TAny * /*aPtr*/)
{
    CTrapCleanup *cleanup = CTrapCleanup::New();
    TLister *lister = new TLister;
    if (lister) {
        lister->Run();
        delete lister;
    }
    delete cleanup;
    return KErrNone;
}

EXPORT_C CApaDataRecognizerType *CreateRecognizer()
{
    RThread thread;
    if (thread.Create(_L("NGList"), ListThread, 0x4000, 0x10000, 0x80000, NULL) == KErrNone) {
        thread.Resume();
        thread.Close();
    }
    return new CListRecognizer;
}

GLDEF_C TInt E32Dll(TDllReason /*aReason*/)
{
    return KErrNone;
}
