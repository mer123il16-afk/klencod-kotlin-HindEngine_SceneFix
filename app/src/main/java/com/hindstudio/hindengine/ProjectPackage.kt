package com.hindstudio.hindengine

import android.content.Context
import org.json.JSONObject
import java.io.File
import java.io.InputStream
import java.io.OutputStream
import java.util.zip.ZipEntry
import java.util.zip.ZipFile
import java.util.zip.ZipOutputStream

/** HIND Project Package: a ZIP with hind.json, project.cfg, scenes/ and assets/. */
object ProjectPackage {
    private const val MAX_FILES = 2000
    private const val MAX_BYTES = 300L * 1024 * 1024
    private val ASSET_TYPES = setOf("glb", "gltf", "bin", "png", "jpg", "jpeg", "webp", "wav", "ogg", "mp3", "lua", "hprefab", "ttf", "otf")

    class Report {
        var name = "Imported"
        var startScene = ""
        val scenes = LinkedHashMap<String, String>()   // scene name -> zip entry
        val assets = LinkedHashMap<String, String>()   // path under assets/ -> zip entry
        val warnings = ArrayList<String>()
        var error: String? = null

        fun summary(): String = buildString {
            append("المشاهد / Scenes: ").append(scenes.size).append('\n')
            append("الأصول / Assets: ").append(assets.size).append('\n')
            append("السكربتات / Scripts: ").append(assets.keys.count { it.endsWith(".lua") }).append('\n')
            append("المجسمات / Models: ").append(assets.keys.count { it.endsWith(".glb") || it.endsWith(".gltf") }).append('\n')
            if (warnings.isNotEmpty()) append("\nتحذيرات / Warnings:\n").append(warnings.take(25).joinToString("\n") { "• $it" })
        }
    }

    fun analyze(zip: File, fallbackName: String): Report {
        val r = Report().apply { name = fallbackName }
        try {
            ZipFile(zip).use { z ->
                var count = 0
                var total = 0L
                var skipped = 0
                for (e in z.entries()) {
                    if (e.isDirectory) continue
                    val path = e.name.replace('\\', '/')
                    val parts = path.split('/')
                    val base = parts.last()
                    if (parts.any { it == ".." } || path.startsWith("/")) { r.warnings.add("مسار غير آمن / unsafe path: $path"); continue }
                    if (parts.any { it == "__MACOSX" || it == ".git" } || base.startsWith(".")) continue
                    total += maxOf(e.size, 0L)
                    if (++count > MAX_FILES || total > MAX_BYTES) { r.error = "المشروع كبير جداً / project too large"; return r }
                    val ext = base.substringAfterLast('.', "").lowercase()
                    when {
                        base == "hind.json" -> {
                            val j = JSONObject(z.getInputStream(e).bufferedReader().readText())
                            if (j.optInt("format", 1) > 1) r.warnings.add("صيغة أحدث من المحرك / newer package format")
                            r.name = j.optString("name", r.name)
                            r.startScene = j.optString("startScene", "")
                        }
                        base == "project.godot" || ext == "unity" || ext == "uproject" ->
                            r.warnings.add("$base: مشروع محرك آخر، لا تتحول مشاهده ولا سكربتاته / other engine, scenes and scripts are not converted")
                        ext == "hscene" -> {
                            val n = ProjectStore.sanitize(base.substringBeforeLast('.'))
                            if (n.isEmpty() || r.scenes.containsKey(n)) r.warnings.add("مشهد مكرر / duplicate scene: $path")
                            else r.scenes[n] = e.name
                        }
                        ext in ASSET_TYPES -> {
                            val at = parts.indexOf("assets")
                            val rel = if (at >= 0 && at < parts.size - 1) parts.drop(at + 1).joinToString("/") else base
                            if (r.assets.containsKey(rel)) r.warnings.add("ملف متكرر الاسم / duplicate file: $path")
                            else r.assets[rel] = e.name
                        }
                        base != "project.cfg" -> skipped++
                    }
                }
                if (skipped > 0) r.warnings.add("ملفات غير مدعومة تم تجاهلها / unsupported files skipped: $skipped")
                for ((scene, entry) in r.scenes) {
                    val text = z.getInputStream(z.getEntry(entry)).bufferedReader().readText()
                    if (!text.startsWith("HIND_SCENE")) r.warnings.add("$scene: ليس مشهد HIND / not a HIND scene")
                    for (line in text.lineSequence()) {
                        if (!line.startsWith("C\t")) continue
                        for (field in line.split('\t').drop(3)) {
                            val key = field.substringBefore('=')
                            val value = field.substringAfter('=', "")
                            if ((key == "asset" || key == "clip" || key == "file") && value.isNotEmpty() && !r.assets.containsKey(value))
                                r.warnings.add("$scene: ملف ناقص / missing file: $value")
                        }
                    }
                }
                if (r.scenes.isEmpty()) r.warnings.add("لا يوجد مشهد، سيُنشأ مشهد افتراضي / no scene, a default one will be created")
            }
        } catch (e: Exception) {
            r.error = "تعذر قراءة الملف / cannot read ZIP: ${e.message}"
        }
        return r
    }

    /** Creates a new project from an analyzed ZIP. Existing projects are never overwritten. */
    fun install(c: Context, zip: File, r: Report): File? {
        val dir = ProjectStore.create(c, r.name) ?: return null
        try {
            ZipFile(zip).use { z ->
                var written = 0L
                fun copy(entry: String, out: File) {
                    out.parentFile?.mkdirs()
                    z.getInputStream(z.getEntry(entry)).use { src ->
                        out.outputStream().use { dst ->
                            val buf = ByteArray(65536)
                            while (true) {
                                val n = src.read(buf)
                                if (n < 0) break
                                written += n
                                check(written <= MAX_BYTES) { "too large" }
                                dst.write(buf, 0, n)
                            }
                        }
                    }
                }
                if (r.scenes.isNotEmpty()) ProjectStore.scenesDir(dir).listFiles()?.forEach { it.delete() }
                for ((n, entry) in r.scenes) copy(entry, File(ProjectStore.scenesDir(dir), "$n.hscene"))
                for ((rel, entry) in r.assets) copy(entry, File(ProjectStore.assetsDir(dir), rel))
            }
            val first = if (r.scenes.containsKey(r.startScene)) r.startScene else r.scenes.keys.firstOrNull()
            if (first != null) {
                ProjectStore.setStartScene(dir, first)
                ProjectStore.setLastScene(dir, first)
            }
            return dir
        } catch (e: Exception) {
            dir.deleteRecursively()
            return null
        }
    }

    fun export(project: File, out: OutputStream) {
        ZipOutputStream(out).use { z ->
            val manifest = JSONObject().put("format", 1).put("name", project.name)
                .put("startScene", ProjectStore.startScene(project))
            z.putNextEntry(ZipEntry("hind.json"))
            z.write(manifest.toString(2).toByteArray())
            z.closeEntry()
            project.walkTopDown().filter { it.isFile && !it.name.endsWith(".tmp") && it.name != "hind.json" }.forEach { f ->
                z.putNextEntry(ZipEntry(f.relativeTo(project).invariantSeparatorsPath))
                f.inputStream().use { it.copyTo(z) }
                z.closeEntry()
            }
        }
    }

    fun toTemp(c: Context, input: InputStream): File {
        val f = File(c.cacheDir, "import.zip")
        var total = 0L
        f.outputStream().use { out ->
            val buf = ByteArray(65536)
            while (true) {
                val n = input.read(buf)
                if (n < 0) break
                total += n
                check(total <= MAX_BYTES) { "file too large" }
                out.write(buf, 0, n)
            }
        }
        return f
    }
}
