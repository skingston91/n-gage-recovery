// nglog.mdl: copies the starter boot log off C: and stops.
// One file read. No directory walk, no deletes.
#include <apmrec.h>
#include <apmstd.h>
#include <e32base.h>
#include <e32std.h>
#include <f32file.h>
#include <gdi.h>
#include <w32std.h>

const TInt KUidLog = 0x0E4E5056;
const TInt KStartDelay = 3 * 1000000;
const TInt KShowLoops = 40;
const TInt KShowInterval = 250000;
const TInt KMaxLines = 8;
const TInt KLineLen = 28;

_LIT(KSrc, "C:\\Nokia\\StarterMonLog.txt");
_LIT(KDstDir, "E:\\probe\\");
_LIT(KDst, "E:\\probe\\StarterMonLog.txt");
_LIT(KStatus, "E:\\probe\\logcopy.txt");

class CLogRecognizer : public CApaDataRecognizerType
{
  public:
    CLogRecognizer() : CApaDataRecognizerType(TUid::Uid(KUidLog), CApaDataRecognizerType::ELow)
    {
        iCountDataTypes = 0;
    }
    TUint PreferredBufSize() { return 0; }
    TDataType SupportedDataTypeL(TInt /*aIndex*/) const { return TDataType(); }

  private:
    void DoRecognizeL(const TDesC & /*aName*/, const TDesC8 & /*aBuffer*/) { iConfidence = ENotRecognized; }
};

class TLogCopy
{
  public:
    TLogCopy() : iLineCount(0) {}
    void Run();

  private:
    void AddLine(const TDesC &aLine);
    TInt Copy();
    void WriteStatus(RFs &aFs);
    void ShowWindowL();
    void Paint(CBitmapContext &aGc, const TSize &aSize, const CFont *aFont);

    TBuf<KLineLen> iLines[KMaxLines];
    TInt iLineCount;
    TBuf8<1024> iBuf;
};

void TLogCopy::AddLine(const TDesC &aLine)
{
    if (iLineCount >= KMaxLines) {
        return;
    }
    iLines[iLineCount].Copy(aLine.Left(KLineLen));
    iLineCount++;
}

TInt TLogCopy::Copy()
{
    RFs fs;
    TInt err = fs.Connect();
    TBuf<KLineLen> line;
    line.Format(_L("fs %d"), err);
    AddLine(line);
    if (err != KErrNone) {
        return err;
    }

    TEntry entry;
    err = fs.Entry(KSrc, entry);
    line.Format(_L("src %d"), err);
    AddLine(line);
    if (err == KErrNone) {
        line.Format(_L("size %d"), entry.iSize);
        AddLine(line);
    }

    fs.MkDirAll(KDstDir);
    if (err == KErrNone) {
        RFile in, out;
        err = in.Open(fs, KSrc, EFileRead | EFileShareAny);
        if (err == KErrNone) {
            err = out.Replace(fs, KDst, EFileWrite);
        }
        TInt total = 0;
        while (err == KErrNone) {
            err = in.Read(iBuf);
            if (err != KErrNone || iBuf.Length() == 0) {
                break;
            }
            err = out.Write(iBuf);
            if (err != KErrNone) {
                break;
            }
            total += iBuf.Length();
        }
        in.Close();
        if (err == KErrNone) {
            err = out.Flush();
        }
        out.Close();
        line.Format(_L("copy %d"), err);
        AddLine(line);
        line.Format(_L("bytes %d"), total);
        AddLine(line);
    }

    WriteStatus(fs);
    fs.Close();
    return err;
}

void TLogCopy::WriteStatus(RFs &aFs)
{
    RFile file;
    if (file.Replace(aFs, KStatus, EFileWrite | EFileShareAny) != KErrNone) {
        return;
    }
    for (TInt i = 0; i < iLineCount; i++) {
        TBuf8<KLineLen + 2> out;
        out.Copy(iLines[i]);
        out.Append(_L8("\r\n"));
        file.Write(out);
    }
    file.Flush();
    file.Close();
}

void TLogCopy::Paint(CBitmapContext &aGc, const TSize &aSize, const CFont *aFont)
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

void TLogCopy::ShowWindowL()
{
    RWsSession ws;
    User::LeaveIfError(ws.Connect());
    CleanupClosePushL(ws);

    CWsScreenDevice *screen = new (ELeave) CWsScreenDevice(ws);
    CleanupStack::PushL(screen);
    User::LeaveIfError(screen->Construct());

    RWindowGroup group(ws);
    User::LeaveIfError(group.Construct(KUidLog, ETrue));
    CleanupClosePushL(group);
    group.SetOrdinalPosition(0, 1000);
    group.AutoForeground(ETrue);

    RWindow window(ws);
    User::LeaveIfError(window.Construct(group, KUidLog + 1));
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

void TLogCopy::Run()
{
    User::After(KStartDelay);
    AddLine(_L("LOG copy"));
    Copy();
    TRAPD(err, ShowWindowL());
    (void)err;
}

static TInt LogThread(TAny * /*aPtr*/)
{
    CTrapCleanup *cleanup = CTrapCleanup::New();
    TLogCopy *job = new TLogCopy;
    if (job) {
        job->Run();
        delete job;
    }
    delete cleanup;
    return KErrNone;
}

EXPORT_C CApaDataRecognizerType *CreateRecognizer()
{
    RThread thread;
    if (thread.Create(_L("NGLog"), LogThread, 0x8000, 0x10000, 0x40000, NULL) == KErrNone) {
        thread.Resume();
        thread.Close();
    }
    return new CLogRecognizer;
}

GLDEF_C TInt E32Dll(TDllReason /*aReason*/)
{
    return KErrNone;
}
