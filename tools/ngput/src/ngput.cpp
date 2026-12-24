// ngput.mdl: copies recovered personal files and game saves from the card back to C:.
// Skips Java records, favourites, the old installer list, and incomplete copies.
// Leaves CntModel.ini alone once the phone already has one. At most 100 files per boot.
#include <apmrec.h>
#include <apmstd.h>
#include <e32base.h>
#include <e32std.h>
#include <f32file.h>
#include <gdi.h>
#include <w32std.h>

const TInt KUidPut = 0x0E4E5059;
const TInt KStartDelay = 3 * 1000000;
const TInt KShowLoops = 40;
const TInt KShowInterval = 250000;
const TInt KMaxLines = 10;
const TInt KLineLen = 28;
const TInt KMaxNew = 100;
const TInt KMaxDepth = 10;

_LIT(KRoot, "E:\\put\\");
_LIT(KLog, "E:\\put\\copy.txt");
_LIT(KDone, "E:\\put\\done.txt");

_LIT(KUser, "E:\\userdata\\");
_LIT(KApps, "E:\\rest\\system\\Apps\\");
_LIT(KSchedules, "E:\\rest\\system\\Schedules\\");
_LIT(KT9, "E:\\backup\\C\\system\\Data\\T9UDB0f.DAT");
_LIT(KSavedDecks, "E:\\backup\\C\\system\\Data\\SavedDecks.db");
_LIT(KPartialRms, "E:\\rest\\system\\midp\\Gameloft SA\\untrusted\\MightAndMagic\\1_090_093\\rms.db");
_LIT(KCntModel, "C:\\system\\Data\\CntModel.ini");

class CPutRecognizer : public CApaDataRecognizerType
{
  public:
    CPutRecognizer() : CApaDataRecognizerType(TUid::Uid(KUidPut), CApaDataRecognizerType::ELow)
    {
        iCountDataTypes = 0;
    }
    TUint PreferredBufSize() { return 0; }
    TDataType SupportedDataTypeL(TInt /*aIndex*/) const { return TDataType(); }

  private:
    void DoRecognizeL(const TDesC & /*aName*/, const TDesC8 & /*aBuffer*/) { iConfidence = ENotRecognized; }
};

class TPutCopy
{
  public:
    TPutCopy() : iLineCount(0), iLogOpen(EFalse), iCopied(0), iSkipped(0), iErrors(0), iBudget(KMaxNew) {}
    void Run();

  private:
    void AddLine(const TDesC &aLine);
    void Log(const TDesC &aLine);
    void LogFmt(TRefByValue<const TDesC> aFmt, ...);
    TBool StartsWith(const TDesC &aPath, const TDesC &aPrefix);
    TBool EndsWith(const TDesC &aPath, const TDesC &aSuffix);
    TBool IsLogName(const TDesC &aPath);
    TBool ShouldSkip(const TDesC &aSrc);
    TFileName DestFor(const TDesC &aSrc);
    TInt DestSize(const TDesC &aPath);
    TInt CopyOne(const TDesC &aSrc);
    void CopyTree(const TDesC &aSrc, TInt aDepth);
    void ShowWindowL();
    void Paint(CBitmapContext &aGc, const TSize &aSize, const CFont *aFont);

    RFs iFs;
    RFile iLog;
    TBool iLogOpen;
    TBuf<KLineLen> iLines[KMaxLines];
    TInt iLineCount;
    TInt iCopied;
    TInt iSkipped;
    TInt iErrors;
    TInt iBudget;
    TBuf8<1024> iBuf;
};

void TPutCopy::AddLine(const TDesC &aLine)
{
    if (iLineCount >= KMaxLines) {
        return;
    }
    iLines[iLineCount].Copy(aLine.Left(KLineLen));
    iLineCount++;
}

void TPutCopy::Log(const TDesC &aLine)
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

void TPutCopy::LogFmt(TRefByValue<const TDesC> aFmt, ...)
{
    VA_LIST list;
    VA_START(list, aFmt);
    TBuf<260> line;
    line.FormatList(aFmt, list);
    Log(line);
}

TBool TPutCopy::StartsWith(const TDesC &aPath, const TDesC &aPrefix)
{
    if (aPath.Length() < aPrefix.Length()) {
        return EFalse;
    }
    return aPath.Left(aPrefix.Length()).CompareF(aPrefix) == 0;
}

TBool TPutCopy::EndsWith(const TDesC &aPath, const TDesC &aSuffix)
{
    if (aPath.Length() < aSuffix.Length()) {
        return EFalse;
    }
    return aPath.Right(aSuffix.Length()).CompareF(aSuffix) == 0;
}

TBool TPutCopy::IsLogName(const TDesC &aPath)
{
    return EndsWith(aPath, _L("\\copy.txt")) ||
           EndsWith(aPath, _L("\\done.txt")) ||
           EndsWith(aPath, _L("\\failed.txt"));
}

TBool TPutCopy::ShouldSkip(const TDesC &aSrc)
{
    if (IsLogName(aSrc) || EndsWith(aSrc, _L(".jar"))) {
        return ETrue;
    }
    if (EndsWith(aSrc, _L("\\Appinst.ini"))) {
        return ETrue;
    }
    return aSrc.CompareF(KPartialRms) == 0;
}

TFileName TPutCopy::DestFor(const TDesC &aSrc)
{
    TFileName dst(_L("C:\\"));
    if (StartsWith(aSrc, KUser)) {
        dst.Append(aSrc.Mid(KUser().Length()));
    } else if (StartsWith(aSrc, _L("E:\\rest\\"))) {
        dst.Append(aSrc.Mid(8));
    } else if (StartsWith(aSrc, _L("E:\\backup\\C\\"))) {
        dst.Append(aSrc.Mid(12));
    }
    return dst;
}

TInt TPutCopy::DestSize(const TDesC &aPath)
{
    TEntry entry;
    if (iFs.Entry(aPath, entry) != KErrNone) {
        return -1;
    }
    return entry.iSize;
}

TInt TPutCopy::CopyOne(const TDesC &aSrc)
{
    if (ShouldSkip(aSrc)) {
        iSkipped++;
        LogFmt(_L("skip %S"), &aSrc);
        return KErrNone;
    }
    TEntry src;
    TInt err = iFs.Entry(aSrc, src);
    if (err != KErrNone) {
        iErrors++;
        LogFmt(_L("src %d %S"), err, &aSrc);
        return err;
    }
    TFileName dst = DestFor(aSrc);
    if (dst.Length() <= 3) {
        iErrors++;
        LogFmt(_L("bad dest %S"), &aSrc);
        return KErrArgument;
    }
    if (dst.CompareF(KCntModel) == 0 && DestSize(dst) >= 0) {
        iSkipped++;
        LogFmt(_L("keep %S"), &dst);
        return KErrNone;
    }
    if (DestSize(dst) == src.iSize) {
        iSkipped++;
        LogFmt(_L("same %S"), &dst);
        return KErrNone;
    }
    if (iBudget <= 0) {
        return KErrNone;
    }
    LogFmt(_L("try %S"), &aSrc);
    TParsePtrC parse(dst);
    iFs.MkDirAll(parse.DriveAndPath());
    RFile in, out;
    err = in.Open(iFs, aSrc, EFileRead | EFileShareAny);
    if (err != KErrNone) {
        iErrors++;
        LogFmt(_L("open %d %S"), err, &aSrc);
        return err;
    }
    err = out.Replace(iFs, dst, EFileWrite);
    if (err != KErrNone) {
        in.Close();
        iErrors++;
        LogFmt(_L("create %d %S"), err, &dst);
        return err;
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
    if (err == KErrNone && total != src.iSize) {
        err = KErrCorrupt;
    }
    if (err != KErrNone) {
        iFs.Delete(dst);
        iErrors++;
        LogFmt(_L("copy %d %S"), err, &aSrc);
        return err;
    }
    iCopied++;
    iBudget--;
    LogFmt(_L("ok %d %S"), total, &dst);
    return KErrNone;
}

void TPutCopy::CopyTree(const TDesC &aSrc, TInt aDepth)
{
    if (aDepth > KMaxDepth || iBudget <= 0) {
        return;
    }
    CDir *list = NULL;
    TFileName wild(aSrc);
    wild.Append(_L("*"));
    TInt err = iFs.GetDir(wild, KEntryAttNormal | KEntryAttDir | KEntryAttHidden | KEntryAttSystem,
                          ESortNone, list);
    if (err != KErrNone) {
        iErrors++;
        LogFmt(_L("dir %d %S"), err, &aSrc);
        return;
    }
    for (TInt i = 0; i < list->Count() && iBudget > 0; i++) {
        const TEntry &e = (*list)[i];
        TFileName path(aSrc);
        path.Append(e.iName);
        if (e.IsDir()) {
            path.Append(_L("\\"));
            CopyTree(path, aDepth + 1);
        } else {
            CopyOne(path);
        }
    }
    delete list;
}

void TPutCopy::Paint(CBitmapContext &aGc, const TSize &aSize, const CFont *aFont)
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

void TPutCopy::ShowWindowL()
{
    RWsSession ws;
    User::LeaveIfError(ws.Connect());
    CleanupClosePushL(ws);

    CWsScreenDevice *screen = new (ELeave) CWsScreenDevice(ws);
    CleanupStack::PushL(screen);
    User::LeaveIfError(screen->Construct());

    RWindowGroup group(ws);
    User::LeaveIfError(group.Construct(KUidPut, ETrue));
    CleanupClosePushL(group);
    group.SetOrdinalPosition(0, 1000);
    group.AutoForeground(ETrue);

    RWindow window(ws);
    User::LeaveIfError(window.Construct(group, KUidPut + 1));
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

void TPutCopy::Run()
{
    User::After(KStartDelay);
    AddLine(_L("PUT copy"));
    if (iFs.Connect() != KErrNone) {
        AddLine(_L("fs fail"));
        TRAPD(ignore, ShowWindowL());
        return;
    }
    iFs.MkDirAll(KRoot);
    if (iLog.Open(iFs, KLog, EFileWrite | EFileShareAny) != KErrNone &&
        iLog.Create(iFs, KLog, EFileWrite | EFileShareAny) != KErrNone) {
        iLogOpen = EFalse;
    } else {
        TInt pos = 0;
        iLog.Seek(ESeekEnd, pos);
        iLogOpen = ETrue;
        Log(_L("put copy start"));
    }

    CopyOne(KT9);
    CopyOne(KSavedDecks);
    CopyTree(KUser, 0);
    CopyTree(KApps, 0);
    CopyTree(KSchedules, 0);

    TBuf<KLineLen> line;
    line.Format(_L("copied %d"), iCopied);
    AddLine(line);
    line.Format(_L("skipped %d"), iSkipped);
    AddLine(line);
    line.Format(_L("errors %d"), iErrors);
    AddLine(line);
    line.Format(_L("left %d"), iBudget);
    AddLine(line);
    LogFmt(_L("copied %d skipped %d errors %d left %d"), iCopied, iSkipped, iErrors, iBudget);

    if (iBudget > 0 && iErrors == 0 && iCopied == 0) {
        RFile done;
        if (done.Replace(iFs, KDone, EFileWrite) == KErrNone) {
            _LIT8(KOk, "put complete\r\n");
            done.Write(KOk);
            done.Close();
        }
        AddLine(_L("PUT done"));
        Log(_L("put complete"));
    } else if (iBudget <= 0) {
        AddLine(_L("PUT more"));
        Log(_L("put more"));
    } else {
        AddLine(_L("PUT partial"));
        Log(_L("put partial"));
    }

    if (iLogOpen) {
        iLog.Close();
    }
    iFs.Close();
    TRAPD(err, ShowWindowL());
    (void)err;
}

static TInt PutThread(TAny * /*aPtr*/)
{
    CTrapCleanup *cleanup = CTrapCleanup::New();
    TPutCopy *job = new TPutCopy;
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
    if (thread.Create(_L("NGPut"), PutThread, 0x8000, 0x10000, 0x40000, NULL) == KErrNone) {
        thread.Resume();
        thread.Close();
    }
    return new CPutRecognizer;
}

GLDEF_C TInt E32Dll(TDllReason /*aReason*/)
{
    return KErrNone;
}
