package com.tradingcharts

import android.content.res.Configuration
import android.graphics.Color
import android.opengl.GLES30
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import java.io.File
import java.nio.ByteBuffer
import java.util.Locale
import javax.microedition.khronos.egl.EGL10
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.egl.EGLContext
import javax.microedition.khronos.opengles.GL10
import org.json.JSONObject
import org.junit.Assume.assumeTrue
import org.junit.Test
import org.junit.runner.RunWith

/** Runs on the instrumentation thread. The host compares the raw frames against versioned PNGs. */
@RunWith(AndroidJUnit4::class)
class OffscreenChartTest {
  private val context = InstrumentationRegistry.getInstrumentation().targetContext

  @Test
  fun renderFixtures() {
    assumeTrue(InstrumentationRegistry.getArguments().getString("visual") == "true")
    val fixtures = JSONObject(File(context.filesDir, "fixtures.json").readText())
    val scenes = fixtures.getJSONArray("scenes")
    val values = fixtures.getJSONArray("history")
    val history = DoubleArray(values.length()) { values.getDouble(it) }
    for (index in 0 until scenes.length()) {
      withContext { gl, format ->
        val scene = scenes.getJSONObject(index)
        val scale = scene.getInt("scale")
        val width = fixtures.getInt("width") * scale
        val height = fixtures.getInt("height") * scale
        val display =
            Configuration().apply {
              densityDpi = 160 * scale
              fontScale = 1f
              setLocale(Locale.UK)
            }
        val resources = context.createConfigurationContext(display).resources
        val config = ChartConfig.fromJson(scene.getString("config"), resources.displayMetrics)
        val renderer =
            ChartRenderer(resources, { error("Unexpected Canvas fallback") }) {
              error("Missing GLES instance programs")
            }
        val engine = ChartEngineNative.nativeCreate()
        try {
          check(ChartEngineNative.setConfig(engine, config) == 0)
          ChartEngineNative.nativeSetSize(engine, width.toFloat(), height.toFloat())
          check(ChartEngineNative.nativeSetHistory(engine, history) == 0)
          check(
              ChartEngineNative.nativeSetPriceLine(
                  engine,
                  "limit",
                  101.65,
                  "Limit",
                  "#8470EB",
                  Color.parseColor("#8470EB"),
              )
          )
          renderer.onSurfaceCreated(gl, format)
          renderer.onSurfaceChanged(gl, width, height)
          val pool = ContentVertexBufferPool()
          val name = scene.getString("name")
          withTarget(width, height) {
            val first = checkNotNull(ChartEngineNative.snapshot(engine, config, null, pool))
            check(!first.snapshot.needsCanvasLabels())
            renderer.submit(first)
            renderer.onDrawFrame(gl)
            readPixels(name, width, height)
            scene.optJSONArray("selection")?.let { point ->
              ChartEngineNative.nativeSetCrosshair(
                  engine,
                  true,
                  point.getDouble(0).toFloat() * scale,
                  point.getDouble(1).toFloat() * scale,
              )
              val next =
                  checkNotNull(ChartEngineNative.snapshot(engine, config, first.snapshot, pool))
              check(next.snapshot.crosshairInstances != null && next.contentVertices == null)
              renderer.submit(next)
              renderer.onDrawFrame(gl)
              readPixels("$name-selected", width, height)

              var previous = next.snapshot
              fun verify(step: String) {
                val current =
                    checkNotNull(ChartEngineNative.snapshot(engine, previous.config, previous, pool))
                renderer.submit(current)
                renderer.onDrawFrame(gl)
                val incremental = pixels(width, height)
                // A new configuration identity forces the entire text batch and atlas to rebuild.
                previous = current.snapshot.copy(config = previous.config.copy())
                renderer.submit(ChartFrame(previous, null))
                renderer.onDrawFrame(gl)
                check(incremental.contentEquals(pixels(width, height))) {
                  "Stale text in $name-$step"
                }
              }
              val y = (point.getDouble(1).toFloat() + 27f) * scale
              ChartEngineNative.nativeSetCrosshair(
                  engine,
                  true,
                  point.getDouble(0).toFloat() * scale,
                  y,
              )
              verify("vertical")
              ChartEngineNative.nativeSetCrosshair(engine, true, 65f * scale, y)
              verify("horizontal")
              ChartEngineNative.nativeRemovePriceLine(engine, "limit")
              verify("remove-line")
              val last = history.copyOfRange(history.size - 6, history.size)
              last[2] = 108.0
              last[4] = 107.0
              check(ChartEngineNative.nativeUpdateCandle(engine, last) == 0)
              verify("live")
              ChartEngineNative.nativePan(engine, 39f * scale)
              verify("pan")
              ChartEngineNative.nativeZoom(engine, 1.8, 152f * scale)
              verify("zoom")
              ChartEngineNative.nativeSetCrosshair(engine, false, 0f, 0f)
              verify("clear")
            }
          }
        } finally {
          ChartEngineNative.nativeDestroy(engine)
        }
      }
    }
  }

  private fun pixels(width: Int, height: Int): ByteArray {
    val pixels = ByteBuffer.allocateDirect(width * height * 4)
    GLES30.glReadPixels(0, 0, width, height, GLES30.GL_RGBA, GLES30.GL_UNSIGNED_BYTE, pixels)
    check(GLES30.glGetError() == GLES30.GL_NO_ERROR)
    pixels.rewind()
    return ByteArray(pixels.remaining()).also { pixels.get(it) }
  }

  private fun readPixels(name: String, width: Int, height: Int) {
    File(context.filesDir, "$name.raw").writeBytes(pixels(width, height))
  }

  private fun withTarget(width: Int, height: Int, draw: () -> Unit) {
    val texture = IntArray(1)
    val framebuffer = IntArray(1)
    GLES30.glGenTextures(1, texture, 0)
    GLES30.glGenFramebuffers(1, framebuffer, 0)
    try {
      GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, texture[0])
      GLES30.glTexStorage2D(GLES30.GL_TEXTURE_2D, 1, GLES30.GL_RGBA8, width, height)
      GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, 0)
      GLES30.glBindFramebuffer(GLES30.GL_FRAMEBUFFER, framebuffer[0])
      GLES30.glFramebufferTexture2D(
          GLES30.GL_FRAMEBUFFER,
          GLES30.GL_COLOR_ATTACHMENT0,
          GLES30.GL_TEXTURE_2D,
          texture[0],
          0,
      )
      check(
          GLES30.glCheckFramebufferStatus(GLES30.GL_FRAMEBUFFER) == GLES30.GL_FRAMEBUFFER_COMPLETE
      )
      draw()
    } finally {
      GLES30.glDeleteFramebuffers(1, framebuffer, 0)
      GLES30.glDeleteTextures(1, texture, 0)
    }
  }

  // EGL10 supplies the GL10 and EGLConfig required by GLSurfaceView.Renderer.
  // The context itself is GLES3. Only the texture framebuffer receives chart pixels.
  private fun withContext(draw: (GL10, EGLConfig) -> Unit) {
    val egl = EGLContext.getEGL() as EGL10
    val display = egl.eglGetDisplay(EGL10.EGL_DEFAULT_DISPLAY)
    check(egl.eglInitialize(display, IntArray(2)))
    var surface = EGL10.EGL_NO_SURFACE
    var gpu = EGL10.EGL_NO_CONTEXT
    try {
      val attributes =
          intArrayOf(
              EGL10.EGL_SURFACE_TYPE,
              EGL10.EGL_PBUFFER_BIT,
              EGL10.EGL_RENDERABLE_TYPE,
              0x40, // EGL_OPENGL_ES3_BIT
              EGL10.EGL_NONE,
          )
      val configs = arrayOfNulls<EGLConfig>(1)
      check(egl.eglChooseConfig(display, attributes, configs, 1, IntArray(1)))
      val config = checkNotNull(configs[0])
      gpu =
          egl.eglCreateContext(
              display,
              config,
              EGL10.EGL_NO_CONTEXT,
              intArrayOf(0x3098, 3, EGL10.EGL_NONE),
          )
      check(gpu != EGL10.EGL_NO_CONTEXT)
      val size = intArrayOf(EGL10.EGL_WIDTH, 1, EGL10.EGL_HEIGHT, 1, EGL10.EGL_NONE)
      surface = egl.eglCreatePbufferSurface(display, config, size)
      check(surface != EGL10.EGL_NO_SURFACE && egl.eglMakeCurrent(display, surface, surface, gpu))
      draw(gpu.gl as GL10, config)
    } finally {
      egl.eglMakeCurrent(display, EGL10.EGL_NO_SURFACE, EGL10.EGL_NO_SURFACE, EGL10.EGL_NO_CONTEXT)
      if (surface != EGL10.EGL_NO_SURFACE) egl.eglDestroySurface(display, surface)
      if (gpu != EGL10.EGL_NO_CONTEXT) egl.eglDestroyContext(display, gpu)
      egl.eglTerminate(display)
    }
  }
}
