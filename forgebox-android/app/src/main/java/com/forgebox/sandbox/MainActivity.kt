package com.forgebox.sandbox

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import com.forgebox.sandbox.ui.WorkshopScreen
import com.forgebox.sandbox.ui.theme.ForgeboxTheme

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            ForgeboxTheme {
                WorkshopScreen()
            }
        }
    }
}
