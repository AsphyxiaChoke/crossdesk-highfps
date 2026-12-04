package cn.crossdesk.mobile;

import android.content.Context;
import android.content.SharedPreferences;
import androidx.test.platform.app.InstrumentationRegistry;
import org.junit.*;
import java.util.UUID;
import static org.junit.Assert.*;

public class VirtualMousePreferenceTest {
    private Context context;
    private String name;
    private SharedPreferences options;
    private VirtualMousePreference preference;

    @Before public void setup(){
        context=InstrumentationRegistry.getInstrumentation().getTargetContext();
        name="virtual-mouse-"+UUID.randomUUID();
        options=context.getSharedPreferences(name,0);
        preference=new VirtualMousePreference(options);
    }
    @After public void cleanup(){
        context.deleteSharedPreferences(name);
    }

    @Test public void upgradeStartsVisibleAndSurvivesRecreation(){
        // 未保存过偏好时延续原默认值。
        assertTrue(preference.visible());
        preference.setVisible(false);
        assertFalse(preference.visible());
        // 新建偏好对象后仍可读取上次保存的值。
        assertFalse(new VirtualMousePreference(options).visible());
        preference.setVisible(true);
        assertTrue(new VirtualMousePreference(options).visible());
    }

    @Test public void sessionToggleSavesTheSamePreferenceAsSettings(){
        assertTrue(preference.visible());
        assertFalse(preference.toggle());
        assertFalse(options.getBoolean(VirtualMousePreference.KEY,true));
        // 设置页与会话菜单读写同一个偏好。
        assertFalse(new VirtualMousePreference(options).visible());
        assertTrue(preference.toggle());
        assertTrue(options.getBoolean(VirtualMousePreference.KEY,false));
    }

    @Test public void pointerModeAndTemporaryHidingDoNotChangeThePreference(){
        assertTrue(preference.visible());
        // 游戏、原生触控、画中画和连接等待均不能修改保存值。
        assertFalse(VirtualMousePreference.shown(true,true,false,false,false));
        assertFalse(VirtualMousePreference.shown(true,false,true,false,false));
        assertFalse(VirtualMousePreference.shown(true,false,false,true,false));
        assertFalse(VirtualMousePreference.shown(true,false,false,false,true));
        assertTrue(preference.visible());
        assertTrue(VirtualMousePreference.shown(true,false,false,false,false));
        // 临时隐藏结束后，用户之前选择的隐藏仍然生效。
        preference.setVisible(false);
        assertFalse(VirtualMousePreference.shown(false,false,false,false,false));
    }

}
