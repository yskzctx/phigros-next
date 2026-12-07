import com.phigros.next.Catalog;
import com.phigros.next.RksEngine;
import com.phigros.next.SaveCrypto;
import com.phigros.next.SaveService;
import java.io.File;
import java.io.FileInputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Collections;
import java.util.List;
import java.util.Map;

/** End-to-end host verification for Catalog, SaveCrypto, RksEngine, and SaveService. */
public class BackendTest {
    private static void check(boolean cond, String msg) {
        if (!cond) throw new AssertionError("FAILED: " + msg);
    }

    public static void main(String[] args) throws Exception {
        File assets = new File(args[0]);

        // 1. Test Catalog against real 4.1.0 offsets-161.tsv
        try (FileInputStream in = new FileInputStream(new File(assets, "offsets-161.tsv"))) {
            Catalog.loadFromStream(in);
        }
        int[] stats = Catalog.stats(null);
        check(stats[0] > 3000, "Assembly-CSharp methods > 3000, got " + stats[0]);
        check(stats[1] > 10000, "Other assembly methods > 10000, got " + stats[1]);
        check(stats[2] > 4000, "Unity icalls > 4000, got " + stats[2]);
        check(stats[3] > 6000, "Field offsets > 6000, got " + stats[3]);

        int[] clickJudge = Catalog.game(null, "ClickControl", "Judge");
        check(clickJudge.length > 0 && clickJudge[0] == 0x1d84954, "ClickControl.Judge == 0x1d84954");
        int[] loadImg = Catalog.method(null, "UnityEngine.ImageConversionModule.dll", "UnityEngine.ImageConversion", "LoadImage");
        check(loadImg.length > 0, "ImageConversion.LoadImage present in multi-assembly lookup");
        int[] spriteTex = Catalog.unity(null, "UnityEngine.Sprite::get_texture()");
        check(spriteTex.length > 0 && spriteTex[0] == 0x3c6ff0c, "Unity icall Sprite::get_texture == 0x3c6ff0c");
        check(Catalog.field(null, "score.combo") == 0x4c, "score.combo == 0x4c");
        check(Catalog.field(null, "ScoreControl", "isAllPerfect") == 0x50, "ScoreControl.isAllPerfect == 0x50");
        check(Catalog.field(null, "LevelResultInfo", "maxCombo") == 0x34, "LevelResultInfo.maxCombo == 0x34");
        byte[] prol = Catalog.prologue(null, 0x1d84954);
        check(prol != null && prol.length == 16 && (prol[0] & 0xff) == 0xea, "ClickControl.Judge prologue bytes match");
        System.out.println("Catalog OK: game=" + stats[0] + " otherAsm=" + stats[1]
                + " icalls=" + stats[2] + " fields=" + stats[3]);

        // 2. Test RksEngine against real 4.1.0 chart-catalog.tsv
        List<RksEngine.Chart> catalog;
        try (FileInputStream in = new FileInputStream(new File(assets, "chart-catalog.tsv"))) {
            catalog = RksEngine.parseCatalog(in);
        }
        check(catalog.size() == 1072, "4.1.0 catalog size == 1072, got " + catalog.size());
        float maxRks = RksEngine.maximumRks(catalog);
        check(maxRks > 16.5f && maxRks < 18.0f, "maxRks sane: " + maxRks);
        float[] targets = {0.0f, 1.25f, 11.5f, 15.6789f, 16.5f, maxRks};
        for (float t : targets) {
            List<RksEngine.Record> recs = RksEngine.generateForTarget(catalog, t);
            float got = RksEngine.calculate(recs);
            check(Math.abs(got - t) < 0.0001f, "RKS target " + t + " -> got " + got);
        }
        System.out.println("RksEngine OK: charts=" + catalog.size() + " maxRks=" + String.format("%.4f", maxRks));

        // 3. Test SaveService end-to-end on temporary PlayerPrefs XML
        Path tempDir = Files.createTempDirectory("phigros-next-test");
        File prefs = tempDir.resolve("com.PigeonGames.Phigros.v2.playerprefs.xml").toFile();
        File backups = tempDir.resolve("snapshots").toFile();
        String templateXml = SaveCrypto.readUtf8(new File(assets, "all-ap-410.xml"));

        // Seed minimal real player save with 1 real score and custom playerID
        String baseXml = "<?xml version='1.0' encoding='utf-8' standalone='yes' ?>\n<map>\n</map>\n";
        Map<String, String> seed = new java.util.LinkedHashMap<String, String>();
        seed.put("playerID", "TestPlayer");
        seed.put("offset", "25");
        seed.put("Introduction.Record.EZ", "{\"s\":950000,\"a\":98.5,\"c\":0}");
        SaveCrypto.writeAtomicUtf8(prefs, SaveCrypto.mergePlainEntries(baseXml, seed));
        File initialSnap = SaveService.snapshotFile(prefs, backups, "initial");

        // 3a. Full unlock keeping existing scores
        SaveService.applyFullUnlockToFile(prefs, backups, templateXml, catalog, SaveService.UnlockOptions.fullUnlockKeepScores());
        SaveService.Summary s1 = SaveService.inspectFile(prefs, catalog);
        Map<String, String> d1 = SaveCrypto.decryptXmlEntries(SaveCrypto.readUtf8(prefs));
        check("TestPlayer".equals(d1.get("playerID")), "playerID preserved");
        check("{\"s\":950000,\"a\":98.5,\"c\":0}".equals(d1.get("Introduction.Record.EZ")), "existing score preserved");
        check(s1.chartRecords == 1072, "all 1072 charts unlocked, got " + s1.chartRecords);
        check(s1.apRecords == 0, "0-score unlock invented 0 APs");
        check(s1.collections == 320 && s1.illustrations == 336 && s1.avatars == 109,
                "unlocks complete: c=" + s1.collections + " i=" + s1.illustrations + " a=" + s1.avatars);

        // 3b. Target RKS 15.6789
        float achieved = SaveService.applyTargetRksToFile(prefs, backups, templateXml, catalog, 15.6789f, null);
        SaveService.Summary s2 = SaveService.inspectFile(prefs, catalog);
        check(Math.abs(achieved - 15.6789f) < 0.0001f, "achieved RKS matches");
        check(Math.abs(s2.rks - 15.6789f) < 0.0001f, "inspected RKS matches: " + s2.rks);

        // 3c. Full AP
        SaveService.applyFullUnlockToFile(prefs, backups, templateXml, catalog, SaveService.UnlockOptions.fullAllAp());
        SaveService.Summary s3 = SaveService.inspectFile(prefs, catalog);
        check(s3.apRecords == 1072, "all 1072 APs written");
        check(Math.abs(s3.rks - maxRks) < 0.0001f, "full AP RKS == maxRks");

        // 3d. Single chart edit
        SaveService.updateChartRecordInFile(prefs, backups, "STARGAZERS.proxime.0.Record.AT", 998000, 99.5f, 1);
        Map<String, String> d4 = SaveCrypto.decryptXmlEntries(SaveCrypto.readUtf8(prefs));
        check("{\"s\":998000,\"a\":99.5,\"c\":1}".equals(d4.get("STARGAZERS.proxime.0.Record.AT")), "single chart updated");

        // 3e. Restore initial snapshot
        SaveService.restoreSnapshotToFile(initialSnap, prefs, backups);
        SaveService.Summary s5 = SaveService.inspectFile(prefs, catalog);
        check(s5.chartRecords == 1 && s5.totalEntries == 3, "initial snapshot restored cleanly");
        check(SaveService.listSnapshotsInDir(backups).size() >= 5, "auto-backups created");

        // 3f. Custom unlock: CHART_MODE_NONE + avatars + AT flags + Data 256GB + ChallengeRank 548
        SaveService.UnlockOptions custom = new SaveService.UnlockOptions();
        custom.chartMode = SaveService.UnlockOptions.CHART_MODE_NONE;
        custom.allAp = false;
        custom.singleSongs = false;
        custom.collections = false;
        custom.illustrations = false;
        custom.avatars = true;
        custom.chapterFlags = false;
        custom.atUnlockFlags = true;
        custom.setDataMoney = true;
        custom.dataMoneyGb = 256;
        custom.dataMoneyMb = 0;
        custom.setChallengeRank = true;
        custom.challengeRank = 548;
        custom.preserveProfile = true;
        SaveService.applyFullUnlockToFile(prefs, backups, templateXml, catalog, custom);
        SaveService.Summary s6 = SaveService.inspectFile(prefs, catalog);
        Map<String, String> d6 = SaveCrypto.decryptXmlEntries(SaveCrypto.readUtf8(prefs));
        check(s6.chartRecords == 1, "CHART_MODE_NONE touched 0 extra charts, got " + s6.chartRecords);
        check(s6.avatars == 109 && s6.collections == 0 && s6.illustrations == 0, "only avatars unlocked");
        check("256".equals(d6.get("NumOfMoney2")), "NumOfMoney2 == 256");
        check("548".equals(d6.get("ChallengeModeRank")), "ChallengeModeRank == 548");
        check("True".equals(d6.get("DistortedFateINSGrade")), "AT unlock flag set");
        check("TestPlayer".equals(d6.get("playerID")), "playerID still preserved");

        System.out.println("SaveService OK: unlock/rks/all-ap/custom/edit/snapshot/restore all passed!");
        System.out.println("ALL BACKEND TESTS PASSED");
    }
}
