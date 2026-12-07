package com.orbital.sim.ui.theme

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

object OrbitalColors {
    val ObsidianBg = Color(0xFF060911)
    val PanelSurface = Color(0xFF101624)
    val PanelElevated = Color(0xFF161F33)
    val HairlineBorder = Color(0xFF23304A)
    val CyanAccent = Color(0xFF22D3EE)
    val BlueAccent = Color(0xFF3B82F6)
    val AmberCaution = Color(0xFFF59E0B)
    val CrimsonCritical = Color(0xFFF43F5E)
    val EmeraldNominal = Color(0xFF10B981)
    val TextPrimary = Color(0xFFF1F5F9)
    val TextMuted = Color(0xFF94A3B8)
}

private val OrbitalDarkScheme = darkColorScheme(
    primary = OrbitalColors.CyanAccent,
    onPrimary = OrbitalColors.ObsidianBg,
    secondary = OrbitalColors.BlueAccent,
    onSecondary = OrbitalColors.TextPrimary,
    background = OrbitalColors.ObsidianBg,
    onBackground = OrbitalColors.TextPrimary,
    surface = OrbitalColors.PanelSurface,
    onSurface = OrbitalColors.TextPrimary,
    surfaceVariant = OrbitalColors.PanelElevated,
    onSurfaceVariant = OrbitalColors.TextMuted,
    outline = OrbitalColors.HairlineBorder,
    error = OrbitalColors.CrimsonCritical
)

@Composable
fun OrbitalTheme(content: @Composable () -> Unit) {
    MaterialTheme(colorScheme = OrbitalDarkScheme, content = content)
}
