package com.phigros.next.ui

import android.content.Context
import com.phigros.next.SaveBridgeProvider
import com.phigros.next.Store

/**
 * Dual-mode backend abstraction shared between:
 *  - Cross-process LSPosed / Vector Module App (com.phigros.next -> queues one-shot jobs + SaveBridgeProvider)
 *  - Future In-Process Embedded Launcher Edition (same MIUIX console launches UnityPlayerActivity directly
 *    and invokes SaveService/Native in-process with zero restart queue).
 */
enum class RuntimeHostMode {
    CROSS_PROCESS_MODULE,
    IN_PROCESS_LAUNCHER
}

data class CustomUnlockConfig(
    val chartMode: Int,          // 0=none, 1=unlock keep scores, 2=all AP
    val singleSongs: Boolean,
    val collections: Boolean,
    val illustrations: Boolean,
    val avatars: Boolean,
    val chapters: Boolean,
    val atFlags: Boolean,
    val setDataMoney: Boolean,
    val moneyGb: Int,
    val moneyMb: Int,
    val setChallengeRank: Boolean,
    val challengeRank: Int,
    val preserveProfile: Boolean
) {
    fun enabledItemCount(): Int {
        var n = 0
        if (chartMode != 0) n++
        if (singleSongs) n++
        if (collections) n++
        if (illustrations) n++
        if (avatars) n++
        if (chapters) n++
        if (atFlags) n++
        if (setDataMoney) n++
        if (setChallengeRank) n++
        return n
    }

    fun chartModeLabel(): String = when (chartMode) {
        0 -> "不改动谱面记录"
        2 -> "全 1,072 谱面写满 AP"
        else -> "全谱面解锁（保留已有成绩）"
    }

    fun buildSummaryLines(): String {
        val parts = mutableListOf<String>()
        parts += "谱面处理：${chartModeLabel()}"
        val items = mutableListOf<String>()
        if (singleSongs) items += "单曲"
        if (collections) items += "收藏品"
        if (illustrations) items += "曲绘"
        if (avatars) items += "头像"
        if (chapters) items += "主线/魔王"
        if (atFlags) items += "AT前置"
        parts += if (items.isEmpty()) "内容解锁：无" else "内容解锁：${items.joinToString(" / ")}"
        if (setDataMoney) {
            val moneyTxt = if (moneyGb > 0 && moneyMb > 0) "${moneyGb} GB ${moneyMb} MB"
            else if (moneyGb > 0) "$moneyGb GB"
            else "$moneyMb MB"
            parts += "Data 货币：设为 $moneyTxt"
        }
        if (setChallengeRank) {
            parts += "课题段位：${formatChallengeRank(challengeRank)}"
        }
        parts += if (preserveProfile) "个人资料与设置：保留原值" else "个人资料与设置：允许覆盖"
        return parts.joinToString("\n")
    }

    companion object {
        fun fromStore(s: Store): CustomUnlockConfig = CustomUnlockConfig(
            chartMode = s.optChartMode,
            singleSongs = s.optSingle,
            collections = s.optCollections,
            illustrations = s.optIllustrations,
            avatars = s.optAvatars,
            chapters = s.optChapters,
            atFlags = s.optAtFlags,
            setDataMoney = s.optSetMoney,
            moneyGb = s.optMoneyGb,
            moneyMb = s.optMoneyMb,
            setChallengeRank = s.optSetChallenge,
            challengeRank = s.optChallengeRank,
            preserveProfile = s.optPreserveProfile
        )

        fun formatChallengeRank(rank: Int): String {
            if (rank <= 0) return "无段位 (0)"
            val tier = rank / 100
            val score = rank % 100
            val colorName = when (tier) {
                1 -> "绿"
                2 -> "蓝"
                3 -> "红"
                4 -> "金"
                5 -> "彩"
                else -> "段位$tier"
            }
            return "$colorName $score ($rank)"
        }
    }
}

object PhigrosBackendBridge {
    fun detectHostMode(context: Context): RuntimeHostMode {
        val pkg = context.packageName
        return if (pkg == "com.PigeonGames.Phigros" || pkg == "com.PigeonGames.Phigros.offline") {
            RuntimeHostMode.IN_PROCESS_LAUNCHER
        } else {
            RuntimeHostMode.CROSS_PROCESS_MODULE
        }
    }

    fun applyCustomToStore(s: Store, cfg: CustomUnlockConfig) {
        s.optChartMode = cfg.chartMode
        s.optSingle = cfg.singleSongs
        s.optCollections = cfg.collections
        s.optIllustrations = cfg.illustrations
        s.optAvatars = cfg.avatars
        s.optChapters = cfg.chapters
        s.optAtFlags = cfg.atFlags
        s.optSetMoney = cfg.setDataMoney
        s.optMoneyGb = cfg.moneyGb
        s.optMoneyMb = cfg.moneyMb
        s.optSetChallenge = cfg.setChallengeRank
        s.optChallengeRank = cfg.challengeRank
        s.optPreserveProfile = cfg.preserveProfile
    }

    fun readLiveStatus(context: Context): SaveBridgeProvider.LiveStatus {
        return SaveBridgeProvider.readLiveStatus(context)
    }
}
