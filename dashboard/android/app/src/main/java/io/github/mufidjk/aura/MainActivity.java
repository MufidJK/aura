package io.github.mufidjk.aura;

import android.os.Bundle;
import androidx.activity.EdgeToEdge;
import androidx.core.content.ContextCompat;
import com.getcapacitor.BridgeActivity;

public class MainActivity extends BridgeActivity {

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        EdgeToEdge.enable(this);
        // Without this, the screen is white until the page is drawn, also in dark mode.
        if (bridge != null) {
            bridge.getWebView().setBackgroundColor(ContextCompat.getColor(this, R.color.page));
        }
    }
}
