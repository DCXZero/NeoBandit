package com.swordfish.lemuroid.lib.saves

import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.nativelib.NativeSaves

/*
   Why does this class exist? Because shit happens and we want to make sure we are prepared.
   This is the issue:

   User enables auto-save, plays, disables auto-save, plays for 10h, saves in game, re-enables
   auto-save and loses 10h worth of game.

   If the game's own save isn't the one it had at the time of the autosave, we avoid loading the
   state. This is also handy if different cores share the same SRAM file. NeoBandit: found by its
   contents, so an old save copied by hand or synced from another device counts too; by date only
   for an autosave that doesn't tell (RetroArch's). */
class SavesCoherencyEngine(
    val savesManager: SavesManager,
    val statesManager: StatesManager,
) {
    /** [saveRAM]: the game's own save, as it's about to be loaded. */
    suspend fun shouldDiscardAutoSaveState(
        game: Game,
        coreID: CoreID,
        saveRAM: ByteArray?,
    ): Boolean {
        if (saveRAM == null) return false
        val autoSave = statesManager.getAutoSaveInfo(game, coreID)
        if (!autoSave.exists) return false
        return NativeSaves.saveReplacesAutoSave(
            statesManager.getAutoSaveCrc(game, coreID),
            saveRAM,
            savesManager.getSaveRAMInfo(game).date,
            autoSave.date,
        )
    }
}
