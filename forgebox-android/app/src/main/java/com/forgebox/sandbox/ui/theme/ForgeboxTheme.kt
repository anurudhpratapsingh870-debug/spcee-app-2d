package com.forgebox.sandbox.ui.theme

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

// 60-30-10 Industrial Workshop Color Polarity
val AnodizedSlateCanvas = Color(0xFF11161E)
val DraftingGridLine = Color(0xFF1C2430)
val BrushedSteelSurface = Color(0xEB1A222E)
val MachinedBorder = Color(0xFF2E3A4B)
val TitaniumWhiteText = Color(0xFFF1F5F9)
val TechnicalSlateText = Color(0xFF94A3B8)
val SafetyAmberAccent = Color(0xFFF59E0B)
val WeldCyanAccent = Color(0xFF38BDF8)
val FractureCrimsonAccent = Color(0xFFEF4444)

private val ForgeboxColorScheme = darkColorScheme(
    primary = SafetyAmberAccent,
    secondary = WeldCyanAccent,
    tertiary = FractureCrimsonAccent,
    background = AnodizedSlateCanvas,
    surface = BrushedSteelSurface,
    onPrimary = Color(0xFF0F172A),
    onSecondary = Color(0xFF0F172A),
    onBackground = TitaniumWhiteText,
    onSurface = TitaniumWhiteText
)

@Composable
fun ForgeboxTheme(content: @Composable () -> Unit) {
    MaterialTheme(
        colorScheme = ForgeboxColorScheme,
        content = content
    )
}
