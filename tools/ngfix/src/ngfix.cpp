// ngfix.mdl: delete two KErrCorrupt MIDP folders found on C:.
// If a corrupt folder cannot be deleted, its parent is renamed on C: so
// MIDP no longer walks the broken path.
#include <apmrec.h>
#include <apmstd.h>
#include <e32base.h>
#include <e32std.h>
#include <f32file.h>
#include <gdi.h>
#include <w32std.h>

const TInt KUidFix = 0x0E4E5054;
const TInt KStartDelay = 3 * 1000000;
const TInt KShowLoops = 100;
const TInt KShowInterval = 250000;
const TInt KMaxLines = 12;
const TInt KLineLen = 28;
const TInt KMaxDepth = 8;

_LIT(KProbeDir, "E:\\probe\\");
_LIT(KFixLog, "E:\\probe\\fix.txt");
_LIT(KBackupRoot, "E:\\probe\\backup\\");

_LIT(KNynParent, "C:\\system\\midp\\Gameloft SA\\untrusted\\NYNights\\");
_LIT(KNynLeaf, "C:\\system\\midp\\Gameloft SA\\untrusted\\NYNights\\1_090_0917\\");
_LIT(KNynBak, "E:\\probe\\backup\\NYNights\\");
_LIT(KNynRenamed, "C:\\system\\midp\\Gameloft SA\\untrusted\\NYNights_bad\\");

_LIT(KScParent, "C:\\system\\midp\\Gameloft SA\\untrusted\\SC-CT\\");
_LIT(KScLeaf, "C:\\system\\midp\\Gameloft SA\\untrusted\\SC-CT\\1_091_097\\");
_LIT(KScBak, "E:\\probe\\backup\\SC-CT\\");
_LIT(KScRenamed, "C:\\system\\midp\\Gameloft SA\\untrusted\\SC-CT_bad\\");

class CFixRecognizer : public CApaDataRecognizerType
{
  public:
    CFixRecognizer() : CApaDataRecognizerType(TUid::Uid(KUidFix), CApaDataRecognizerType::ELow)
    {
        iCountDataTypes = 0;
    }
    TUint PreferredBufSize() { return 0; }
    TDataType SupportedDataTypeL(TInt /*aIndex*/) const { return TDataType(); }

  private:
    void DoRecognizeL(const TDesC & /*aName*/, const TDesC8 & /*aBuffer*/) { iConfidence = ENotRecognized; }
};

class TFixer
{
  public:
    TFixer() : iLineCount(0), iLogOpen(EFalse) {}
    void Run();

  private:
    void AddLine(const TDesC &aLine);
    void Log(const TDesC &aLine);
    void LogFmt(TRefByValue<const TDesC> aFmt, ...);
    TInt CopyFile(const TDesC &aSrc, const TDesC &aDst);
    TInt CopyTree(const TDesC &aSrc, const TDesC &aDst, TInt aDepth);
    TInt RemoveTree(const TDesC &aDir, TInt aDepth);
    TInt ProbeDir(const TDesC &aDir);
    void RepairOne(const TDesC &aLeaf, const TDesC &aParent, const TDesC &aBackup,
                   const TDesC &aRenamed, const TDesC &aTag);
    void ShowWindowL();
    void Paint(CBitmapContext &aGc, const TSize &aSize, const CFont *aFont);

    RFs iFs;
    RFile iLog;
    TBool iLogOpen;
    TBuf<KLineLen> iLines[KMaxLines];
    TInt iLineCount;
};

void TFixer::AddLine(const TDesC &aLine)
{
    if (iLineCount >= KMaxLines) {
        return;
    }
    iLines[iLineCount].Copy(aLine.Left(KLineLen));
    iLineCount++;
}

void TFixer::Log(const TDesC &aLine)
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

void TFixer::LogFmt(TRefByValue<const TDesC> aFmt, ...)
{
    VA_LIST list;
    VA_START(list, aFmt);
    TBuf<260> line;
    line.FormatList(aFmt, list);
    Log(line);
}

TInt TFixer::CopyFile(const TDesC &aSrc, const TDesC &aDst)
{
    TParsePtrC parse(aDst);
    iFs.MkDirAll(parse.DriveAndPath());
    RFile in, out;
    TInt err = in.Open(iFs, aSrc, EFileRead | EFileShareReadersOnly);
    if (err != KErrNone) {
        return err;
    }
    err = out.Replace(iFs, aDst, EFileWrite);
    if (err != KErrNone) {
        in.Close();
        return err;
    }
    TBuf8<4096> buf;
    for (;;) {
        err = in.Read(buf);
        if (err != KErrNone || buf.Length() == 0) {
            break;
        }
        err = out.Write(buf);
        if (err != KErrNone) {
            break;
        }
    }
    in.Close();
    if (err == KErrNone) {
        err = out.Flush();
    }
    out.Close();
    return err;
}

TInt TFixer::CopyTree(const TDesC &aSrc, const TDesC &aDst, TInt aDepth)
{
    if (aDepth > KMaxDepth) {
        return KErrGeneral;
    }
    iFs.MkDirAll(aDst);
    CDir *list = NULL;
    TFileName wild(aSrc);
    wild.Append(_L("*"));
    TInt err = iFs.GetDir(wild, KEntryAttNormal | KEntryAttDir | KEntryAttHidden | KEntryAttSystem,
                          ESortNone, list);
    if (err != KErrNone) {
        LogFmt(_L("copy listdir %d %S"), err, &aSrc);
        return err;
    }
    TInt worst = KErrNone;
    for (TInt i = 0; i < list->Count(); i++) {
        const TEntry &e = (*list)[i];
        TFileName src(aSrc);
        TFileName dst(aDst);
        src.Append(e.iName);
        dst.Append(e.iName);
        TInt one;
        if (e.IsDir()) {
            src.Append(_L("\\"));
            dst.Append(_L("\\"));
            one = CopyTree(src, dst, aDepth + 1);
        } else {
            one = CopyFile(src, dst);
            LogFmt(_L("copy file %d %S"), one, &src);
        }
        if (one != KErrNone && worst == KErrNone) {
            worst = one;
        }
    }
    delete list;
    return worst;
}

TInt TFixer::RemoveTree(const TDesC &aDir, TInt aDepth)
{
    if (aDepth > KMaxDepth) {
        return KErrGeneral;
    }
    CDir *list = NULL;
    TFileName wild(aDir);
    wild.Append(_L("*"));
    TInt err = iFs.GetDir(wild, KEntryAttNormal | KEntryAttDir | KEntryAttHidden | KEntryAttSystem,
                          ESortNone, list);
    if (err != KErrNone) {
        LogFmt(_L("del listdir %d %S"), err, &aDir);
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
            one = RemoveTree(path, aDepth + 1);
        } else {
            one = iFs.Delete(path);
            LogFmt(_L("del file %d %S"), one, &path);
        }
        if (one != KErrNone && worst == KErrNone) {
            worst = one;
        }
    }
    delete list;
    TInt gone = iFs.RmDir(aDir);
    LogFmt(_L("rmdir %d %S"), gone, &aDir);
    if (gone != KErrNone && worst == KErrNone) {
        worst = gone;
    }
    return worst;
}

TInt TFixer::ProbeDir(const TDesC &aDir)
{
    CDir *list = NULL;
    TFileName wild(aDir);
    wild.Append(_L("*"));
    TInt err = iFs.GetDir(wild, KEntryAttNormal | KEntryAttDir | KEntryAttHidden | KEntryAttSystem,
                          ESortNone, list);
    delete list;
    return err;
}

void TFixer::RepairOne(const TDesC &aLeaf, const TDesC &aParent, const TDesC &aBackup,
                       const TDesC &aRenamed, const TDesC &aTag)
{
    TBuf<KLineLen> line;
    TInt before = ProbeDir(aLeaf);
    LogFmt(_L("%S before %d"), &aTag, before);
    line.Format(_L("%S before %d"), &aTag, before);
    AddLine(line);

    TInt delErr = RemoveTree(aLeaf, 0);
    if (delErr != KErrNone) {
        TInt gone = iFs.RmDir(aLeaf);
        LogFmt(_L("%S rmdir leaf %d"), &aTag, gone);
        if (gone == KErrNone) {
            delErr = KErrNone;
        }
    }
    if (delErr != KErrNone) {
        delErr = RemoveTree(aParent, 0);
    }
    if (ProbeDir(aLeaf) != KErrPathNotFound && ProbeDir(aLeaf) != KErrNotFound) {
        TInt ren = iFs.Rename(aParent, aRenamed);
        LogFmt(_L("%S rename %d"), &aTag, ren);
        if (ren == KErrNone) {
            delErr = KErrNone;
        } else if (delErr == KErrNone) {
            delErr = ren;
        }
    }
    LogFmt(_L("%S remove %d"), &aTag, delErr);
    line.Format(_L("%S remove %d"), &aTag, delErr);
    AddLine(line);

    TInt after = ProbeDir(aLeaf);
    LogFmt(_L("%S after %d"), &aTag, after);
    line.Format(_L("%S after %d"), &aTag, after);
    AddLine(line);
}

void TFixer::Paint(CBitmapContext &aGc, const TSize &aSize, const CFont *aFont)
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

void TFixer::ShowWindowL()
{
    RWsSession ws;
    User::LeaveIfError(ws.Connect());
    CleanupClosePushL(ws);

    CWsScreenDevice *screen = new (ELeave) CWsScreenDevice(ws);
    CleanupStack::PushL(screen);
    User::LeaveIfError(screen->Construct());

    RWindowGroup group(ws);
    User::LeaveIfError(group.Construct(KUidFix, ETrue));
    CleanupClosePushL(group);
    group.SetOrdinalPosition(0, 1000);
    group.AutoForeground(ETrue);

    RWindow window(ws);
    User::LeaveIfError(window.Construct(group, KUidFix + 1));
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

void TFixer::Run()
{
    User::After(KStartDelay);
    AddLine(_L("FIX start"));
    if (iFs.Connect() != KErrNone) {
        AddLine(_L("fs fail"));
        TRAPD(ignore, ShowWindowL());
        return;
    }
    iFs.MkDirAll(KProbeDir);
    if (iLog.Replace(iFs, KFixLog, EFileWrite | EFileShareAny) == KErrNone) {
        iLogOpen = ETrue;
        Log(_L("fix start"));
    }

    RepairOne(KNynLeaf, KNynParent, KNynBak, KNynRenamed, _L("NY"));
    RepairOne(KScLeaf, KScParent, KScBak, KScRenamed, _L("SC"));

    TVolumeInfo vi;
    TBuf<KLineLen> line;
    if (iFs.Volume(vi, EDriveC) == KErrNone) {
        line.Format(_L("C free %d"), (TInt)vi.iFree.Low());
        AddLine(line);
        Log(line);
    }
    AddLine(_L("FIX done"));
    Log(_L("fix done"));

    if (iLogOpen) {
        iLog.Close();
        iLogOpen = EFalse;
    }
    iFs.Close();
    TRAPD(err, ShowWindowL());
    (void)err;
}

static TInt FixThread(TAny * /*aPtr*/)
{
    CTrapCleanup *cleanup = CTrapCleanup::New();
    TFixer *fixer = new TFixer;
    if (fixer) {
        fixer->Run();
        delete fixer;
    }
    delete cleanup;
    return KErrNone;
}

EXPORT_C CApaDataRecognizerType *CreateRecognizer()
{
    RThread thread;
    if (thread.Create(_L("NGFix"), FixThread, 0x4000, 0x10000, 0x80000, NULL) == KErrNone) {
        thread.Resume();
        thread.Close();
    }
    return new CFixRecognizer;
}

GLDEF_C TInt E32Dll(TDllReason /*aReason*/)
{
    return KErrNone;
}
