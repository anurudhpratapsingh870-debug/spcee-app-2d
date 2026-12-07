package com.orbital.sim.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.CheckCircle
import androidx.compose.material.icons.filled.PlayArrow
import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.orbital.sim.model.CareerState
import com.orbital.sim.model.MissionInfo
import com.orbital.sim.model.OrbitalCatalog
import com.orbital.sim.ui.theme.OrbitalColors
import java.util.Locale

@Composable
fun MissionsScreen(
    career: CareerState,
    activeMissionId: Int,
    onToggleSandbox: (Boolean) -> Unit,
    onStartMission: (Int) -> Unit
) {
    Column(
        modifier = Modifier
            .fillMaxSize()
            .background(OrbitalColors.ObsidianBg)
            .padding(14.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        // Career & Sandbox Progression Header
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .background(OrbitalColors.PanelSurface, RoundedCornerShape(8.dp))
                .border(1.dp, OrbitalColors.HairlineBorder, RoundedCornerShape(8.dp))
                .padding(14.dp),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
                Text("FLIGHT PROGRAM & MISSIONS", color = OrbitalColors.TextPrimary, fontSize = 18.sp, fontWeight = FontWeight.Bold)
                Text(
                    "Completed: ${career.completedMissionIds.size}/7  •  Tech Tier ${career.unlockTier}  •  Funds: $${String.format(Locale.US, "%,d", career.funds)}",
                    color = OrbitalColors.TextMuted,
                    fontSize = 12.sp,
                    fontFamily = FontFamily.Monospace
                )
            }
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Text(
                    if (career.sandboxUnrestricted) "Sandbox" else "Career",
                    color = if (career.sandboxUnrestricted) OrbitalColors.CyanAccent else OrbitalColors.TextPrimary,
                    fontSize = 12.sp,
                    fontWeight = FontWeight.SemiBold
                )
                Switch(
                    checked = career.sandboxUnrestricted,
                    onCheckedChange = onToggleSandbox,
                    colors = SwitchDefaults.colors(checkedThumbColor = OrbitalColors.ObsidianBg, checkedTrackColor = OrbitalColors.CyanAccent)
                )
            }
        }

        LazyColumn(modifier = Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            items(OrbitalCatalog.missions) { mission ->
                val isCompleted = career.completedMissionIds.contains(mission.id)
                val isActive = mission.id == activeMissionId
                MissionCard(
                    mission = mission,
                    isCompleted = isCompleted,
                    isActive = isActive,
                    onStart = { onStartMission(mission.id) }
                )
            }
        }
    }
}

@Composable
private fun MissionCard(
    mission: MissionInfo,
    isCompleted: Boolean,
    isActive: Boolean,
    onStart: () -> Unit
) {
    val borderColor = when {
        isActive -> OrbitalColors.CyanAccent
        isCompleted -> OrbitalColors.EmeraldNominal
        else -> OrbitalColors.HairlineBorder
    }

    Column(
        modifier = Modifier
            .fillMaxWidth()
            .background(OrbitalColors.PanelSurface, RoundedCornerShape(8.dp))
            .border(1.dp, borderColor, RoundedCornerShape(8.dp))
            .padding(14.dp),
        verticalArrangement = Arrangement.spacedBy(8.dp)
    ) {
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Column(modifier = Modifier.weight(1f)) {
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    val code = if (mission.number == 0) "SANDBOX" else "MISSION 0${mission.number}"
                    Text(code, color = OrbitalColors.CyanAccent, fontSize = 11.sp, fontFamily = FontFamily.Monospace, fontWeight = FontWeight.Bold)
                    Text("•  ${mission.difficulty}", color = OrbitalColors.TextMuted, fontSize = 11.sp)
                    if (isCompleted) {
                        Icon(Icons.Default.CheckCircle, contentDescription = "Completed", tint = OrbitalColors.EmeraldNominal, modifier = Modifier.size(16.dp))
                    }
                }
                Text(mission.title, color = OrbitalColors.TextPrimary, fontSize = 16.sp, fontWeight = FontWeight.Bold)
                Text(mission.subtitle, color = OrbitalColors.TextMuted, fontSize = 12.sp)
            }
            Button(
                onClick = onStart,
                colors = ButtonDefaults.buttonColors(
                    containerColor = if (isActive) OrbitalColors.PanelElevated else OrbitalColors.CyanAccent,
                    contentColor = if (isActive) OrbitalColors.CyanAccent else OrbitalColors.ObsidianBg
                ),
                shape = RoundedCornerShape(6.dp)
            ) {
                Icon(Icons.Default.PlayArrow, contentDescription = null, modifier = Modifier.size(18.dp))
                Spacer(Modifier.width(4.dp))
                Text(if (isActive) "RESTART" else "LAUNCH", fontWeight = FontWeight.Bold, fontSize = 12.sp)
            }
        }

        Text(mission.description, color = OrbitalColors.TextPrimary, fontSize = 13.sp, lineHeight = 18.sp)

        Row(
            modifier = Modifier
                .fillMaxWidth()
                .background(OrbitalColors.PanelElevated, RoundedCornerShape(6.dp))
                .padding(horizontal = 10.dp, vertical = 8.dp),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Text("Flight Guidance: ${mission.hint}", color = OrbitalColors.TextMuted, fontSize = 11.sp, modifier = Modifier.weight(1f))
            if (mission.rewardFunds > 0) {
                Spacer(Modifier.width(10.dp))
                Text(
                    "+$${String.format(Locale.US, "%,d", mission.rewardFunds)}",
                    color = OrbitalColors.EmeraldNominal,
                    fontSize = 12.sp,
                    fontFamily = FontFamily.Monospace,
                    fontWeight = FontWeight.Bold
                )
            }
        }
    }
}
