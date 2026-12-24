// ngback.mdl: copies C: to E:\backup\C\ during boot.
// C: is only read. Files already copied with the same size are skipped,
// so a power-off mid-copy can resume on the next boot.
#include <apmrec.h>
#include <apmstd.h>
#include <e32base.h>
#include <e32std.h>
#include <f32file.h>
#include <gdi.h>
#include <w32std.h>

const TInt KUidBack = 0x0E4E5055;
const TInt KStartDelay = 2 * 1000000;
const TInt KShowLoops = 60;
const TInt KShowInterval = 250000;
const TInt KMaxLines = 12;
const TInt KLineLen = 28;
const TInt KMaxDepth = 12;

_LIT(KBackupRoot, "E:\\backup\\");
_LIT(KBackupC, "E:\\backup\\C\\");
_LIT(KLogFile, "E:\\backup\\backup.txt");
_LIT(KDoneFile, "E:\\backup\\done.txt");
_LIT(KStarterSrc, "C:\\Nokia\\StarterMonLog.txt");
_LIT(KStarterDst, "E:\\backup\\StarterMonLog.txt");

class CBackRecognizer : public CApaDataRecognizerType
{
  public:
    CBackRecognizer() : CApaDataRecognizerType(TUid::Uid(KUidBack), CApaDataRecognizerType::ELow)
    {
        iCountDataTypes = 0;
    }
    TUint PreferredBufSize() { return 0; }
    TDataType SupportedDataTypeL(TInt /*aIndex*/) const { return TDataType(); }

  private:
    void DoRecognizeL(const TDesC & /*aName*/, const TDesC8 & /*aBuffer*/) { iConfidence = ENotRecognized; }
};

class TBackup
{
  public:
    TBackup()
        : iLineCount(0), iLogOpen(EFalse), iCopied(0), iSkipped(0), iErrors(0), iBytes(0)
    {
    }
    void Run();

  private:
    void AddLine(const TDesC &aLine);
    void Log(const TDesC &aLine);
    void LogFmt(TRefByValue<const TDesC> aFmt, ...);
    TInt DestSize(const TDesC &aPath);
    TInt CopyFile(const TDesC &aSrc, const TDesC &aDst, TInt aSrcSize);
    void CopyTree(const TDesC &aSrc, const TDesC &aDst, TInt aDepth);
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
    TInt iBytes;
    TBuf8<4096> iBuf;
};

void TBackup::AddLine(const TDesC &aLine)
{
    if (iLineCount >= KMaxLines) {
        return;
    }
    iLines[iLineCount].Copy(aLine.Left(KLineLen));
    iLineCount++;
}

void TBackup::Log(const TDesC &aLine)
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

void TBackup::LogFmt(TRefByValue<const TDesC> aFmt, ...)
{
    VA_LIST list;
    VA_START(list, aFmt);
    TBuf<260> line;
    line.FormatList(aFmt, list);
    Log(line);
}

TInt TBackup::DestSize(const TDesC &aPath)
{
    TEntry entry;
    if (iFs.Entry(aPath, entry) != KErrNone) {
        return -1;
    }
    return entry.iSize;
}

TInt TBackup::CopyFile(const TDesC &aSrc, const TDesC &aDst, TInt aSrcSize)
{
    if (DestSize(aDst) == aSrcSize) {
        iSkipped++;
        return KErrNone;
    }
    TParsePtrC parse(aDst);
    iFs.MkDirAll(parse.DriveAndPath());
    RFile in, out;
    TInt err = in.Open(iFs, aSrc, EFileRead | EFileShareAny);
    if (err != KErrNone) {
        return err;
    }
    err = out.Replace(iFs, aDst, EFileWrite);
    if (err != KErrNone) {
        in.Close();
        return err;
    }
    TInt total = 0;
    for (;;) {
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
    if (err == KErrNone && total != aSrcSize) {
        err = KErrCorrupt;
    }
    if (err != KErrNone) {
        iFs.Delete(aDst);
        return err;
    }
    iCopied++;
    iBytes += total;
    return KErrNone;
}

void TBackup::CopyTree(const TDesC &aSrc, const TDesC &aDst, TInt aDepth)
{
    if (aDepth > KMaxDepth) {
        iErrors++;
        LogFmt(_L("depth %S"), &aSrc);
        return;
    }
    iFs.MkDirAll(aDst);
    CDir *list = NULL;
    TFileName wild(aSrc);
    wild.Append(_L("*"));
    TInt err = iFs.GetDir(wild, KEntryAttNormal | KEntryAttDir | KEntryAttHidden | KEntryAttSystem,
                          ESortNone, list);
    if (err != KErrNone) {
        iErrors++;
        LogFmt(_L("ERR %d %S"), err, &aSrc);
        return;
    }
    for (TInt i = 0; i < list->Count(); i++) {
        const TEntry &e = (*list)[i];
        TFileName src(aSrc);
        TFileName dst(aDst);
        if (src.Length() + e.iName.Length() + 1 > src.MaxLength()) {
            iErrors++;
            continue;
        }
        src.Append(e.iName);
        dst.Append(e.iName);
        if (e.IsDir()) {
            src.Append(_L("\\"));
            dst.Append(_L("\\"));
            CopyTree(src, dst, aDepth + 1);
        } else {
            TInt one = CopyFile(src, dst, e.iSize);
            if (one != KErrNone) {
                iErrors++;
                LogFmt(_L("copy %d %S"), one, &src);
            }
        }
    }
    delete list;
}

void TBackup::Paint(CBitmapContext &aGc, const TSize &aSize, const CFont *aFont)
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

void TBackup::ShowWindowL()
{
    RWsSession ws;
    User::LeaveIfError(ws.Connect());
    CleanupClosePushL(ws);

    CWsScreenDevice *screen = new (ELeave) CWsScreenDevice(ws);
    CleanupStack::PushL(screen);
    User::LeaveIfError(screen->Construct());

    RWindowGroup group(ws);
    User::LeaveIfError(group.Construct(KUidBack, ETrue));
    CleanupClosePushL(group);
    group.SetOrdinalPosition(0, 1000);
    group.AutoForeground(ETrue);

    RWindow window(ws);
    User::LeaveIfError(window.Construct(group, KUidBack + 1));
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

void TBackup::Run()
{
    User::After(KStartDelay);
    AddLine(_L("BACKUP start"));
    if (iFs.Connect() != KErrNone) {
        AddLine(_L("fs fail"));
        TRAPD(ignore, ShowWindowL());
        return;
    }

    TEntry done;
    if (iFs.Entry(KDoneFile, done) == KErrNone) {
        AddLine(_L("already done"));
        iFs.Close();
        TRAPD(ignore, ShowWindowL());
        return;
    }

    iFs.MkDirAll(KBackupRoot);
    iFs.MkDirAll(KBackupC);
    if (iLog.Open(iFs, KLogFile, EFileWrite | EFileShareAny) != KErrNone &&
        iLog.Create(iFs, KLogFile, EFileWrite | EFileShareAny) != KErrNone) {
        iLogOpen = EFalse;
    } else {
        TInt pos = 0;
        iLog.Seek(ESeekEnd, pos);
        iLogOpen = ETrue;
        Log(_L("backup start"));
    }

    CopyTree(_L("C:\\"), KBackupC, 0);
    TEntry starterEntry;
    if (iFs.Entry(KStarterSrc, starterEntry) == KErrNone) {
        CopyFile(KStarterSrc, KStarterDst, starterEntry.iSize);
    } else {
        Log(_L("no StarterMonLog"));
    }

    TBuf<KLineLen> line;
    line.Format(_L("copied %d"), iCopied);
    AddLine(line);
    line.Format(_L("skipped %d"), iSkipped);
    AddLine(line);
    line.Format(_L("errors %d"), iErrors);
    AddLine(line);
    line.Format(_L("bytes %d"), iBytes);
    AddLine(line);
    LogFmt(_L("copied %d skipped %d errors %d bytes %d"), iCopied, iSkipped, iErrors, iBytes);

    if (iErrors == 0) {
        RFile doneFile;
        if (doneFile.Replace(iFs, KDoneFile, EFileWrite) == KErrNone) {
            _LIT8(KOk, "backup complete\r\n");
            doneFile.Write(KOk);
            doneFile.Close();
        }
        AddLine(_L("BACKUP done"));
        Log(_L("backup complete"));
    } else {
        AddLine(_L("BACKUP partial"));
        Log(_L("backup partial"));
    }

    if (iLogOpen) {
        iLog.Close();
        iLogOpen = EFalse;
    }
    iFs.Close();
    TRAPD(err, ShowWindowL());
    (void)err;
}

static TInt BackThread(TAny * /*aPtr*/)
{
    CTrapCleanup *cleanup = CTrapCleanup::New();
    TBackup *backup = new TBackup;
    if (backup) {
        backup->Run();
        delete backup;
    }
    delete cleanup;
    return KErrNone;
}

EXPORT_C CApaDataRecognizerType *CreateRecognizer()
{
    RThread thread;
    if (thread.Create(_L("NGBack"), BackThread, 0x10000, 0x10000, 0x80000, NULL) == KErrNone) {
        thread.Resume();
        thread.Close();
    }
    return new CBackRecognizer;
}

GLDEF_C TInt E32Dll(TDllReason /*aReason*/)
{
    return KErrNone;
}
