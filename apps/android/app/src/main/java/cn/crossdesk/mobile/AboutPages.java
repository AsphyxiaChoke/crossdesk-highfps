package cn.crossdesk.mobile;

import android.text.TextUtils;
import android.text.format.Formatter;
import android.view.Gravity;
import android.view.View;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;
import java.util.List;

/** 显示随包提供的版本、版权及构建资料。 */
final class AboutPages {
    private final MainActivity activity;
    private final MobileUi ui;
    private final Runnable settings;
    private final LicenseCatalog catalog;
    private final PersonalUpdateManager updates;
    private TextView updateVersion, updateNotes, updateStatus, updatePrimary, updateCheck, updateCancel;
    private ProgressBar updateProgress;
    AboutPages(MainActivity activity,MobileUi ui,Runnable settings,PersonalUpdateManager updates){
        this.activity=activity;this.ui=ui;this.settings=settings;
        this.updates=updates;
        LicenseCatalog loaded;try{loaded=new LicenseCatalog(activity);}catch(Exception error){loaded=null;}catalog=loaded;
    }
    // A document route stores its parent and catalog asset, never the document body.
    void restore(String route) {
        if (catalog==null || route.equals("about")) { show(); return; }
        String[] parts=route.split("#",2);
        String parent=parts[0];
        if (parent.equals("open-source")) { components(); return; }
        if (parent.equals("source")) {
            if (parts.length==2 && catalog.source!=null) {
                try {
                    for (LicenseCatalog.Document doc:LicenseCatalog.documents(catalog.source.optJSONArray("buildDocuments"))) {
                        if (doc.asset.equals(parts[1])) { document(parent,L10n.tr("构建说明"),doc,this::source); return; }
                    }
                } catch (org.json.JSONException ignored) {
                    // The source page below displays the catalog error.
                }
            }
            source();
            return;
        }
        LicenseCatalog.Component item=catalog.find(parent.substring(parent.indexOf(':')+1));
        if (item==null) { show(); return; }
        boolean build=parent.startsWith("build:");
        Runnable back=item.id.equals("crossdesk")?this::show:this::components;
        Runnable openParent=build?()->buildSources(item,back):()->component(item,back);
        if (parts.length==2) {
            for (LicenseCatalog.Document doc:build?item.buildDocuments:item.documents) {
                if (doc.asset.equals(parts[1])) {
                    document(parent,build?doc.title:item.documentTitle(doc),doc,openParent);
                    return;
                }
            }
        }
        openParent.run();
    }
    void show(){
        LinearLayout content=activity.formPage("about",activity.getString(R.string.app_name),settings);
        String installedVersion = applicationVersion();
        long installedCode = PersonalUpdateInstaller.currentVersionCode(activity);
        if (updates != null && installedCode > 0) installedVersion += " (b" + installedCode + ")";
        LinearLayout version=activity.section(content,"");value(version,L10n.tr("版本"),installedVersion);
        if (updates != null) {
            ui.gap(content,16);
            addUpdateCard(content);
        }
        ui.gap(content,28);
        actionLink(version,L10n.tr("复制诊断 ID"),()->activity.copyDiagnostics(false));
        actionLink(version,L10n.tr("复制最近故障信息"),()->activity.copyDiagnostics(true));
        if(catalog==null){unavailable(content);return;}
        LinearLayout links=activity.section(content,"");
        activity.link(links,L10n.tr("软件许可"),"",()->component(catalog.find("crossdesk"),this::show));ui.divider(links);
        activity.link(links,L10n.tr("开源组件"),"",this::components);ui.divider(links);
        activity.link(links,L10n.tr("源码与构建说明"),"",this::source);
        activity.footer(content,L10n.tr("许可与版权声明可离线查阅。"));
    }

    private void addUpdateCard(LinearLayout content) {
        LinearLayout card = activity.section(content, L10n.tr("软件更新"));
        card.setPadding(ui.dp(16), ui.dp(10), ui.dp(16), ui.dp(10));
        updateVersion = ui.text("", 16, true);
        card.addView(updateVersion);
        updateStatus = ui.text("", 14, false);
        updateStatus.setPadding(0, ui.dp(4), 0, ui.dp(4));
        card.addView(updateStatus);
        updateNotes = ui.text("", 14, false);
        updateNotes.setTextColor(ui.secondary);
        updateNotes.setTextIsSelectable(true);
        updateNotes.setPadding(0, ui.dp(4), 0, ui.dp(8));
        card.addView(updateNotes);
        updateProgress = new ProgressBar(activity, null, android.R.attr.progressBarStyleHorizontal);
        updateProgress.setMax(1000);
        card.addView(updateProgress, ui.size(-1, 20));
        updatePrimary = ui.primary("", this::updatePrimaryAction);
        card.addView(updatePrimary, ui.size(-1, -2));
        updateCheck = ui.action("", ui.blue, activity::checkPersonalUpdate);
        card.addView(updateCheck, ui.size(-1, -2));
        updateCancel = ui.action(L10n.tr("取消"), ui.red, updates::cancelDownload);
        card.addView(updateCancel, ui.size(-1, -2));
        renderUpdate(updates.snapshot());
        activity.maybeInstallPersonalUpdate();
    }

    void renderUpdate(PersonalUpdateManager.Snapshot update) {
        if (updateProgress == null) return;
        PersonalUpdateManifest.AndroidArtifact artifact = update.artifact;
        String version = artifact == null ? "" : L10n.format("发现新版本 v{0} (b{1})", artifact.versionName, artifact.versionCode);
        String notes = artifact == null ? "" : artifact.notes;
        setUpdateText(updateVersion, version);
        setUpdateText(updateNotes, notes);

        String status = "";
        String primary = "";
        String check = L10n.tr("检查更新");
        boolean downloading = update.state == PersonalUpdateManager.State.DOWNLOADING;
        boolean verifying = update.state == PersonalUpdateManager.State.VERIFYING;
        switch (update.state) {
            case IDLE:
                status = L10n.tr("点击检查自用版更新");
                break;
            case CHECKING:
                status = L10n.tr("正在检查更新…");
                check = L10n.tr("检查中…");
                break;
            case UP_TO_DATE:
                status = L10n.tr("当前已是最新版本");
                break;
            case AVAILABLE:
                status = Formatter.formatShortFileSize(activity, artifact.size);
                primary = L10n.tr("下载并安装更新");
                break;
            case DOWNLOADING:
                status = L10n.format("正在下载更新… {0}%（{1} / {2}）", 100 * update.receivedBytes / artifact.size,
                        Formatter.formatShortFileSize(activity, update.receivedBytes),
                        Formatter.formatShortFileSize(activity, artifact.size));
                check = "";
                break;
            case VERIFYING:
                status = L10n.tr("正在校验安装包…");
                check = "";
                break;
            case READY_TO_INSTALL:
                if (PersonalUpdateInstaller.canRequestPackageInstalls(activity)) {
                    status = L10n.tr("安装包已校验通过，可立即安装");
                    primary = L10n.tr("立即安装更新");
                } else {
                    status = L10n.tr("需要允许本应用安装更新包，授权后返回即可继续安装。");
                    primary = L10n.tr("前往授权并安装");
                }
                break;
            case FAILED:
                status = updateFailure(update.failure);
                primary = L10n.tr("重试");
                if (artifact == null) check = "";
                break;
        }
        setUpdateText(updateStatus, status);
        updateStatus.setTextColor(update.failure == null ? ui.secondary : ui.red);
        setUpdateText(updatePrimary, primary);
        setUpdateText(updateCheck, check);
        updateCheck.setEnabled(update.state != PersonalUpdateManager.State.CHECKING);
        updateCheck.setAlpha(updateCheck.isEnabled() ? 1 : .45f);
        updateCancel.setVisibility(downloading ? View.VISIBLE : View.GONE);
        updateProgress.setVisibility(downloading || verifying ? View.VISIBLE : View.GONE);
        updateProgress.setIndeterminate(verifying);
        if (downloading) updateProgress.setProgress((int)(1000L * update.receivedBytes / artifact.size));
    }

    private static void setUpdateText(TextView view, String text) {
        if (!TextUtils.equals(view.getText(), text)) view.setText(text);
        view.setVisibility(text.isEmpty() ? View.GONE : View.VISIBLE);
    }

    private void updatePrimaryAction() {
        PersonalUpdateManager.Snapshot update = updates.snapshot();
        if (update.state == PersonalUpdateManager.State.READY_TO_INSTALL) activity.installPersonalUpdate();
        else if (update.artifact != null) activity.downloadPersonalUpdate();
        else activity.checkPersonalUpdate();
    }

    private String updateFailure(PersonalUpdateManager.Failure failure) {
        if (failure == null) return L10n.tr("更新检查失败，请稍后重试");
        switch (failure) {
            case MANIFEST: return L10n.tr("更新清单无效，请稍后重试");
            case TLS: return L10n.tr("无法验证更新服务器证书");
            case DOWNLOAD: return L10n.tr("更新下载失败，请稍后重试");
            case SPACE: return L10n.tr("存储空间不足，无法下载更新");
            case INTEGRITY: return L10n.tr("安装包校验失败，已删除临时文件");
            case PACKAGE: return L10n.tr("安装包身份、版本或签名不匹配，已删除临时文件");
            case INSTALL: return L10n.tr("无法打开系统安装器");
            default: return L10n.tr("更新检查失败，请稍后重试");
        }
    }
    private String applicationVersion(){
        return activity.applicationVersion();
    }
    private void components(){
        LinearLayout content=activity.formPage("open-source",L10n.tr("开源组件"),this::show);
        LinearLayout notice=activity.section(content,L10n.tr("OpenFEC 告知"));
        paragraph(notice,L10n.tr("本应用使用 OpenFEC 提供前向纠错功能，遵循 CeCILL-C 1.0 许可。该许可规定了有限保证及责任限制，详情见许可全文。"),ui.secondary);
        ui.divider(notice);paragraph(notice,"(c) Copyright 2009 - 2012 INRIA - All rights reserved",ui.ink);ui.divider(notice);
        activity.link(notice,L10n.tr("OpenFEC 许可与源码"),"",()->component(catalog.find("openfec"),this::components));ui.gap(content,28);
        LinearLayout list=activity.section(content,"");boolean first=true;
        for(LicenseCatalog.Component item:catalog.components){
            if(item.id.equals("crossdesk")||item.id.equals("openfec"))continue;
            if(!first)ui.divider(list);first=false;
            LinearLayout row=ui.row();row.setPadding(ui.dp(16),ui.dp(12),ui.dp(12),ui.dp(12));
            LinearLayout labels=ui.column();labels.addView(ui.text(item.name,16,false));ui.gap(labels,4);
            TextView license=ui.text(item.license,12,false);license.setTextColor(ui.secondary);labels.addView(license);
            row.addView(labels,new LinearLayout.LayoutParams(0,-2,1));TextView chevron=ui.text(" ›",23,false);chevron.setTextColor(ui.mutedIcon);row.addView(chevron);
            row.setContentDescription(item.name+"，"+item.license);row.setClickable(true);row.setFocusable(true);row.setOnClickListener(v->component(item,this::components));list.addView(row);
        }
        activity.footer(content,L10n.tr("各组件遵循所列开源许可证，其授予的权利不受本应用普通使用条款限制。"));
    }
    private void component(LicenseCatalog.Component item,Runnable back){
        LinearLayout content=activity.formPage("license:"+item.id,item.name,back);LinearLayout info=activity.section(content,"");
        String version=item.id.equals("crossdesk")?applicationVersion():item.version.length()==40?item.version.substring(0,12):item.version;
        value(info,L10n.tr("版本"),version);ui.divider(info);value(info,L10n.tr("许可"),item.license);ui.divider(info);
        value(info,L10n.tr("源码出处"),item.sourceURL);
        if(!item.buildDocuments.isEmpty()||!item.buildSourceURL.isEmpty()){
            ui.divider(info);
            if(!item.buildDocuments.isEmpty())activity.link(info,L10n.tr("构建配方与项目补丁"),"",()->buildSources(item,back));
            else value(info,L10n.tr("构建配方与项目补丁"),item.buildSourceURL);
        }
        ui.gap(content,16);LinearLayout docs=activity.section(content,L10n.tr("许可与版权声明"));
        for(int i=0;i<item.documents.size();i++){
            if(i>0)ui.divider(docs);LicenseCatalog.Document document=item.documents.get(i);
            activity.link(docs,item.documentTitle(document),"",()->document("license:"+item.id,item.documentTitle(document),document,()->component(item,back)));
        }
    }
    private void source(){
        LinearLayout content=activity.formPage("source",L10n.tr("源码与构建说明"),this::show);
        LinearLayout info=activity.section(content,L10n.tr("本版本源码与构建说明"));
        if(catalog.source==null){paragraph(info,L10n.tr("本版本源码信息暂不可用。"),ui.secondary);return;}
        String revision=catalog.source.optString("revision","");String tag=catalog.source.isNull("tag")?"":catalog.source.optString("tag","");
        value(info,L10n.tr("源码版本"),tag.isEmpty()?revision:tag+"\n"+revision);ui.divider(info);
        if(catalog.source.optBoolean("isModified")){paragraph(info,L10n.tr("开发版本包含尚未发布的修改，所列源码出处为基础版本。"),ui.secondary);ui.divider(info);}
        value(info,L10n.tr("源码出处"),catalog.source.optString("sourceURL",catalog.find("crossdesk").sourceURL));ui.divider(info);
        try{
            List<LicenseCatalog.Document> documents=LicenseCatalog.documents(catalog.source.optJSONArray("buildDocuments"));
            if(!documents.isEmpty())actionLink(info,L10n.tr("构建说明"),()->document("source",L10n.tr("构建说明"),documents.get(0),this::source));
            else value(info,L10n.tr("构建说明"),catalog.source.optString("buildInstructionsURL",""));
        }catch(org.json.JSONException error){paragraph(info,L10n.tr("本版本源码信息暂不可用。"),ui.secondary);}
    }
    private void buildSources(LicenseCatalog.Component item,Runnable back){
        LinearLayout content=activity.formPage("build:"+item.id,L10n.tr("构建配方与项目补丁"),()->component(item,back));
        if(!item.buildSourceURL.isEmpty()){LinearLayout upstream=activity.section(content,"");value(upstream,L10n.tr("源码出处"),item.buildSourceURL);ui.gap(content,28);}
        LinearLayout docs=activity.section(content,"");
        for(int i=0;i<item.buildDocuments.size();i++){
            if(i>0)ui.divider(docs);LicenseCatalog.Document document=item.buildDocuments.get(i);
            activity.link(docs,document.title,"",()->document("build:"+item.id,document.title,document,()->buildSources(item,back)));
        }
    }
    private void document(String parent,String title,LicenseCatalog.Document document,Runnable back){
        try{activity.licenseDocument(parent+"#"+document.asset,title,LicenseCatalog.read(activity,document.asset),back);}catch(java.io.IOException error){unavailable(activity.formPage(parent+"#"+document.asset,title,back));}
    }
    private void value(LinearLayout parent,String label,String value){
        LinearLayout row=ui.row();row.setPadding(ui.dp(16),ui.dp(14),ui.dp(16),ui.dp(14));
        TextView key=ui.text(label,16,false);key.setPadding(0,0,ui.dp(16),0);row.addView(key);
        TextView content=ui.text(value,16,false);content.setTextColor(ui.secondary);content.setGravity(Gravity.END);content.setTextIsSelectable(true);row.addView(content,new LinearLayout.LayoutParams(0,-2,1));parent.addView(row);
    }
    private void paragraph(LinearLayout parent,String text,int color){TextView view=ui.text(text,13,false);view.setTextColor(color);view.setPadding(ui.dp(16),ui.dp(12),ui.dp(16),ui.dp(12));view.setLineSpacing(ui.dp(3),1);parent.addView(view);}
    private void actionLink(LinearLayout parent,String title,Runnable action){TextView link=ui.action(title,ui.blue,action);link.setTypeface(android.graphics.Typeface.DEFAULT);link.setGravity(Gravity.START|Gravity.CENTER_VERTICAL);link.setPadding(ui.dp(16),ui.dp(12),ui.dp(16),ui.dp(12));parent.addView(link);}
    private void unavailable(LinearLayout content){
        content.setGravity(Gravity.CENTER);ui.gap(content,32);TextView icon=ui.text("▤",36,false);icon.setTextColor(ui.secondary);content.addView(icon);ui.gap(content,12);
        content.addView(ui.text(L10n.tr("无法读取开源许可"),17,true));TextView message=ui.text(L10n.tr("应用中的许可文件缺失或损坏，请重新安装应用。"),14,false);message.setGravity(Gravity.CENTER);message.setTextColor(ui.secondary);content.addView(message);
    }
}
