package com.hindstudio.hindengine

import android.app.Activity
import android.content.Intent
import android.os.Bundle
import android.view.Gravity
import android.view.View
import android.widget.LinearLayout
import android.widget.ScrollView
import java.io.File
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

class ProjectsActivity : Activity() {
    private val REQ_IMPORT = 41
    private val REQ_EXPORT = 42
    private lateinit var list: LinearLayout

    override fun onCreate(b: Bundle?) {
        super.onCreate(b)
        build()
    }

    override fun onResume() { super.onResume(); refresh() }

    private fun build() {
        goImmersive()
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            setBackgroundColor(C.BG)
            layoutDirection = L.dir(this@ProjectsActivity)
            padForCutout(dp(16))
        }
        // left column: brand + actions
        val side = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL; gravity = Gravity.CENTER_VERTICAL }
        side.addView(tv("HIND ENGINE", 26f, C.ORANGE, true))
        side.addView(tv("HIND GAME STUDIO", 12f, C.MUTED, true))
        side.addView(tv(L.t(this, "projects"), 14f, C.MUTED).apply { setPadding(0, dp(10), 0, 0) })
        side.addView(btn(L.t(this, "new_project"), accent = true, sp = 15f) {
            askText(L.t(this, "project_name"), "My Game") { n ->
                val p = ProjectStore.create(this, n)
                if (p != null) open(p) else refresh()
            }
        }, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(14) })
        side.addView(btn("استيراد ZIP / Import") {
            startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), REQ_IMPORT)
        }, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(8) })
        side.addView(btn(L.t(this, "lang_btn")) {
            L.setAr(this, !L.ar(this)); recreate()
        }, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(8) })
        side.addView(tv(L.t(this, "version"), 10f, C.MUTED).apply { setPadding(0, dp(14), 0, 0) })
        side.addView(tv("© " + L.t(this, "created_by"), 10f, C.MUTED))
        root.addView(side, LinearLayout.LayoutParams(dp(230), -1).apply { marginEnd = dp(16); marginStart = dp(16) })
        list = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        root.addView(ScrollView(this).apply { addView(list) }, LinearLayout.LayoutParams(0, -1, 1f))
        setContentView(root)
    }

    private var exporting: File? = null

    override fun onSaveInstanceState(out: Bundle) {
        super.onSaveInstanceState(out)
        out.putString("exporting", exporting?.absolutePath)
    }

    override fun onRestoreInstanceState(state: Bundle) {
        super.onRestoreInstanceState(state)
        exporting = state.getString("exporting")?.let { File(it) }
    }

    private fun say(text: String) = android.widget.Toast.makeText(this, text, android.widget.Toast.LENGTH_LONG).show()

    override fun onActivityResult(request: Int, result: Int, data: Intent?) {
        super.onActivityResult(request, result, data)
        val uri = data?.data ?: return
        if (result != RESULT_OK) return
        if (request == REQ_EXPORT) {
            val project = exporting ?: return
            Thread {
                val ok = try {
                    val out = contentResolver.openOutputStream(uri)
                    if (out != null) { ProjectPackage.export(project, out); true } else false
                } catch (e: Exception) { false }
                runOnUiThread { say(if (ok) "تم التصدير / Exported" else "فشل التصدير / Export failed") }
            }.start()
        } else if (request == REQ_IMPORT) {
            say("جاري الفحص / Analyzing…")
            Thread {
                try {
                    val input = contentResolver.openInputStream(uri) ?: throw IllegalStateException("cannot open")
                    val zip = input.use { ProjectPackage.toTemp(this, it) }
                    val report = ProjectPackage.analyze(zip, "Imported")
                    runOnUiThread { preview(zip, report) }
                } catch (e: Exception) {
                    runOnUiThread { say("فشل الاستيراد / Import failed: " + e.message) }
                }
            }.start()
        }
    }

    private fun preview(zip: File, report: ProjectPackage.Report) {
        if (isFinishing) return
        val error = report.error
        if (error != null) { say(error); return }
        showDialog(dialogBuilder().setTitle(report.name).setMessage(report.summary())
            .setPositiveButton("استيراد / Import") { _, _ ->
                val dir = ProjectPackage.install(this, zip, report)
                if (dir == null) say("فشل الاستيراد / Import failed") else { refresh(); open(dir) }
            }
            .setNegativeButton(L.t(this, "cancel"), null))
    }

    private fun open(p: File) {
        startActivity(Intent(this, EditorActivity::class.java).putExtra("project", p.absolutePath))
    }

    private fun refresh() {
        list.removeAllViews()
        val ps = ProjectStore.list(this)
        if (ps.isEmpty()) {
            list.addView(tv(L.t(this, "no_projects"), 14f, C.MUTED).apply { setPadding(0, dp(30), 0, 0); gravity = Gravity.CENTER })
            return
        }
        val df = SimpleDateFormat("yyyy-MM-dd HH:mm", Locale.US)
        for (p in ps) {
            val row = LinearLayout(this).apply {
                orientation = LinearLayout.HORIZONTAL
                gravity = Gravity.CENTER_VERTICAL
                background = rounded(C.PANEL, 12)
                setPadding(dp(14), dp(12), dp(10), dp(12))
            }
            val info = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
            info.addView(tv(p.name, 16f, C.TEXT, true))
            info.addView(tv(df.format(Date(ProjectStore.lastActivity(p))), 11f, C.MUTED))
            row.addView(info, LinearLayout.LayoutParams(0, -2, 1f))
            row.addView(btn(L.t(this, "open"), true) { open(p) })
            row.addView(btn("ZIP") {
                exporting = p
                startActivityForResult(Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                    .setType("application/zip").putExtra(Intent.EXTRA_TITLE, p.name + ".hind.zip"), REQ_EXPORT)
            }, LinearLayout.LayoutParams(-2, -2).apply { marginStart = dp(6) })
            row.addView(btn(L.t(this, "delete")) {
                showDialog(dialogBuilder().setMessage(L.t(this, "confirm_delete") + "\n" + p.name)
                    .setPositiveButton(L.t(this, "delete")) { _, _ -> ProjectStore.delete(p); refresh() }
                    .setNegativeButton(L.t(this, "cancel"), null))
            }, LinearLayout.LayoutParams(-2, -2).apply { marginStart = dp(6) })
            list.addView(row, LinearLayout.LayoutParams(-1, -2).apply { bottomMargin = dp(8) })
        }
    }
}
