package com.forgebox.sandbox.data

import android.content.Context

class BlueprintRepository(context: Context) {
    private val prefs = context.getSharedPreferences("forgebox_blueprints", Context.MODE_PRIVATE)

    fun saveSlot(slotName: String, serializedBlueprint: String) {
        prefs.edit().putString("slot_$slotName", serializedBlueprint).apply()
    }

    fun loadSlot(slotName: String): String? {
        return prefs.getString("slot_$slotName", null)
    }

    fun listSavedSlots(): List<String> {
        return prefs.all.keys
            .filter { it.startsWith("slot_") }
            .map { it.removePrefix("slot_") }
            .sorted()
    }
}
