// ngclean.mdl: remove restored files that can crash Applications or the installer,
// then copy the mail and picture files the restore listing missed.
#include <apmrec.h>
#include <apmstd.h>
#include <e32base.h>
#include <e32std.h>
#include <f32file.h>
#include <gdi.h>
#include <w32std.h>

const TInt KUidClean = 0x0E4E505A;
const TInt KStartDelay = 3 * 1000000;
const TInt KShowLoops = 80;
const TInt KShowInterval = 250000;
const TInt KMaxLines = 10;
const TInt KLineLen = 28;
const TInt KMaxDepth = 10;

_LIT(KRoot, "E:\\clean\\");
_LIT(KLog, "E:\\clean\\log.txt");
_LIT(KDone, "E:\\clean\\done.txt");
_LIT(KMidp, "C:\\system\\midp\\");
_LIT(KFavourites, "C:\\system\\favourites\\");
_LIT(KEmame, "C:\\system\\Apps\\emame\\");
_LIT(KPico, "C:\\system\\Apps\\picodriveS60\\");
_LIT(KAppInst, "C:\\system\\Apps\\AppInst\\Appinst.ini");

class CCleanRecognizer : public CApaDataRecognizerType
{
  public:
    CCleanRecognizer() : CApaDataRecognizerType(TUid::Uid(KUidClean), CApaDataRecognizerType::ELow)
    {
        iCountDataTypes = 0;
    }
    TUint PreferredBufSize() { return 0; }
    TDataType SupportedDataTypeL(TInt /*aIndex*/) const { return TDataType(); }

  private:
    void DoRecognizeL(const TDesC & /*aName*/, const TDesC8 & /*aBuffer*/) { iConfidence = ENotRecognized; }
};

class TCleanJob
{
  public:
    TCleanJob() : iLineCount(0), iLogOpen(EFalse), iDeleted(0), iCopied(0), iErrors(0) {}
    void Run();

  private:
    void AddLine(const TDesC &aLine);
    void Log(const TDesC &aLine);
    void LogFmt(TRefByValue<const TDesC> aFmt, ...);
    TBool AlreadyDone();
    TInt RemoveContents(const TDesC &aDir, TInt aDepth);
    void RemoveTree(const TDesC &aDir);
    void RemoveFile(const TDesC &aPath);
    TInt CopyOne(const TDesC &aSrc, const TDesC &aDst);
    void MarkDone();
    void ShowWindowL();
    void Paint(CBitmapContext &aGc, const TSize &aSize, const CFont *aFont);

    RFs iFs;
    RFile iLog;
    TBool iLogOpen;
    TBuf<KLineLen> iLines[KMaxLines];
    TInt iLineCount;
    TInt iDeleted;
    TInt iCopied;
    TInt iErrors;
    TBuf8<1024> iBuf;
};

void TCleanJob::AddLine(const TDesC &aLine)
{
    if (iLineCount >= KMaxLines) {
        return;
    }
    iLines[iLineCount].Copy(aLine.Left(KLineLen));
    iLineCount++;
}

void TCleanJob::Log(const TDesC &aLine)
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

void TCleanJob::LogFmt(TRefByValue<const TDesC> aFmt, ...)
{
    VA_LIST list;
    VA_START(list, aFmt);
    TBuf<260> line;
    line.FormatList(aFmt, list);
    Log(line);
}

TBool TCleanJob::AlreadyDone()
{
    TEntry entry;
    return iFs.Entry(KDone, entry) == KErrNone;
}

TInt TCleanJob::RemoveContents(const TDesC &aDir, TInt aDepth)
{
    if (aDepth > KMaxDepth) {
        iErrors++;
        LogFmt(_L("deep %S"), &aDir);
        return KErrGeneral;
    }
    CDir *list = NULL;
    TFileName wild(aDir);
    wild.Append(_L("*"));
    TInt err = iFs.GetDir(wild, KEntryAttNormal | KEntryAttDir | KEntryAttHidden | KEntryAttSystem,
                          ESortNone, list);
    if (err != KErrNone) {
        if (err != KErrPathNotFound && err != KErrNotFound) {
            iErrors++;
            LogFmt(_L("dir %d %S"), err, &aDir);
        }
        return err;
    }
    TInt worst = KErrNone;
    for (TInt i = 0; i < list->Count(); i++) {
        const TEntry &e = (*list)[i];
        TFileName path(aDir);
        path.Append(e.iName);
        TInt one;
        if (e.IsDir()) {
            path.Append(_L("\\"));
            one = RemoveContents(path, aDepth + 1);
            TInt gone = iFs.RmDir(path);
            LogFmt(_L("rmdir %d %S"), gone, &path);
            if (gone != KErrNone && gone != KErrPathNotFound && gone != KErrNotFound) {
                iErrors++;
                if (one == KErrNone) {
                    one = gone;
                }
            }
        } else {
            one = iFs.Delete(path);
            LogFmt(_L("del %d %S"), one, &path);
            if (one == KErrNone) {
                iDeleted++;
            } else if (one != KErrNotFound) {
                iErrors++;
            }
        }
        if (one != KErrNone && worst == KErrNone) {
            worst = one;
        }
    }
    delete list;
    return worst;
}

void TCleanJob::RemoveTree(const TDesC &aDir)
{
    RemoveContents(aDir, 0);
    TInt gone = iFs.RmDir(aDir);
    LogFmt(_L("rmdir %d %S"), gone, &aDir);
    if (gone != KErrNone && gone != KErrPathNotFound && gone != KErrNotFound) {
        iErrors++;
    }
}

void TCleanJob::RemoveFile(const TDesC &aPath)
{
    TInt err = iFs.Delete(aPath);
    LogFmt(_L("del %d %S"), err, &aPath);
    if (err == KErrNone) {
        iDeleted++;
    } else if (err != KErrNotFound && err != KErrPathNotFound) {
        iErrors++;
    }
}

TInt TCleanJob::CopyOne(const TDesC &aSrc, const TDesC &aDst)
{
    TEntry src;
    TInt err = iFs.Entry(aSrc, src);
    if (err != KErrNone) {
        iErrors++;
        LogFmt(_L("src %d %S"), err, &aSrc);
        return err;
    }
    TEntry dstEntry;
    if (iFs.Entry(aDst, dstEntry) == KErrNone && dstEntry.iSize == src.iSize) {
        LogFmt(_L("have %S"), &aDst);
        return KErrNone;
    }
    LogFmt(_L("try %S"), &aSrc);
    TParsePtrC parse(aDst);
    iFs.MkDirAll(parse.DriveAndPath());
    RFile in, out;
    err = in.Open(iFs, aSrc, EFileRead | EFileShareAny);
    if (err != KErrNone) {
        iErrors++;
        LogFmt(_L("open %d %S"), err, &aSrc);
        return err;
    }
    err = out.Replace(iFs, aDst, EFileWrite);
    if (err != KErrNone) {
        in.Close();
        iErrors++;
        LogFmt(_L("create %d %S"), err, &aDst);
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
        iFs.Delete(aDst);
        iErrors++;
        LogFmt(_L("copy %d %S"), err, &aSrc);
        return err;
    }
    iCopied++;
    LogFmt(_L("ok %d %S"), total, &aDst);
    return KErrNone;
}

void TCleanJob::MarkDone()
{
    RFile done;
    if (done.Replace(iFs, KDone, EFileWrite) == KErrNone) {
        _LIT8(KOk, "clean complete\r\n");
        done.Write(KOk);
        done.Close();
    }
}

void TCleanJob::Paint(CBitmapContext &aGc, const TSize &aSize, const CFont *aFont)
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

void TCleanJob::ShowWindowL()
{
    RWsSession ws;
    User::LeaveIfError(ws.Connect());
    CleanupClosePushL(ws);

    CWsScreenDevice *screen = new (ELeave) CWsScreenDevice(ws);
    CleanupStack::PushL(screen);
    User::LeaveIfError(screen->Construct());

    RWindowGroup group(ws);
    User::LeaveIfError(group.Construct(KUidClean, ETrue));
    CleanupClosePushL(group);
    group.SetOrdinalPosition(0, 1000);
    group.AutoForeground(ETrue);

    RWindow window(ws);
    User::LeaveIfError(window.Construct(group, KUidClean + 1));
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

void TCleanJob::Run()
{
    User::After(KStartDelay);
    AddLine(_L("CLEAN start"));
    if (iFs.Connect() != KErrNone) {
        AddLine(_L("fs fail"));
        TRAPD(ignore, ShowWindowL());
        return;
    }
    iFs.MkDirAll(KRoot);
    if (AlreadyDone()) {
        AddLine(_L("already done"));
        AddLine(_L("CLEAN done"));
        iFs.Close();
        TRAPD(err, ShowWindowL());
        (void)err;
        return;
    }
    if (iLog.Replace(iFs, KLog, EFileWrite | EFileShareAny) != KErrNone) {
        iLogOpen = EFalse;
    } else {
        iLogOpen = ETrue;
        Log(_L("clean start"));
    }

    RemoveContents(KMidp, 0);
    RemoveTree(KFavourites);
    RemoveTree(KEmame);
    RemoveTree(KPico);
    RemoveFile(KAppInst);

    CopyOne(_L("E:\\userdata\\system\\Mail\\00001000"), _L("C:\\system\\Mail\\00001000"));
    CopyOne(_L("E:\\userdata\\system\\Mail\\00100001"), _L("C:\\system\\Mail\\00100001"));
    CopyOne(_L("E:\\userdata\\system\\Mail\\00100002"), _L("C:\\system\\Mail\\00100002"));
    CopyOne(_L("E:\\userdata\\Nokia\\Images\\Pictures\\1.ota"), _L("C:\\Nokia\\Images\\Pictures\\1.ota"));
    CopyOne(_L("E:\\userdata\\Nokia\\Images\\Pictures\\2.ota"), _L("C:\\Nokia\\Images\\Pictures\\2.ota"));
    CopyOne(_L("E:\\userdata\\Nokia\\Images\\Pictures\\3.ota"), _L("C:\\Nokia\\Images\\Pictures\\3.ota"));
    CopyOne(_L("E:\\userdata\\Nokia\\Images\\Pictures\\4.ota"), _L("C:\\Nokia\\Images\\Pictures\\4.ota"));

    TBuf<KLineLen> line;
    line.Format(_L("deleted %d"), iDeleted);
    AddLine(line);
    line.Format(_L("copied %d"), iCopied);
    AddLine(line);
    line.Format(_L("errors %d"), iErrors);
    AddLine(line);
    LogFmt(_L("deleted %d copied %d errors %d"), iDeleted, iCopied, iErrors);

    if (iErrors == 0) {
        MarkDone();
        AddLine(_L("CLEAN done"));
        Log(_L("clean complete"));
    } else {
        AddLine(_L("CLEAN partial"));
        Log(_L("clean partial"));
    }

    if (iLogOpen) {
        iLog.Close();
    }
    iFs.Close();
    TRAPD(err, ShowWindowL());
    (void)err;
}

static TInt CleanThread(TAny * /*aPtr*/)
{
    CTrapCleanup *cleanup = CTrapCleanup::New();
    TCleanJob *job = new TCleanJob;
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
    if (thread.Create(_L("NGClean"), CleanThread, 0x8000, 0x10000, 0x40000, NULL) == KErrNone) {
        thread.Resume();
        thread.Close();
    }
    return new CCleanRecognizer;
}

GLDEF_C TInt E32Dll(TDllReason /*aReason*/)
{
    return KErrNone;
}
