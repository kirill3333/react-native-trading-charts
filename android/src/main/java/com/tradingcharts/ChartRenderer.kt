package com.tradingcharts

import android.content.res.Resources
import android.opengl.GLES30
import android.opengl.GLSurfaceView
import android.util.Log
import java.nio.Buffer
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.FloatBuffer
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10

internal class ChartRenderer(
    private val resources: Resources? = null,
    private val markerFallback: () -> Unit = {},
    private val canvasFallback: () -> Unit = {},
    private val onUnsupportedInstances: () -> Unit = {},
) : GLSurfaceView.Renderer {
  val diagnostics =
      if (BuildConfig.TRADING_CHARTS_EXAMPLE_DIAGNOSTICS) {
        ChartRenderingDiagnostics.createOwner()
      } else null

  private var diagnosticsReady = false
  private val pendingLock = Any()
  private var pendingFrame: ChartFrame? = null
  private var renderedSnapshot: ChartSnapshot? = null
  private var currentContent: ContentVertexBufferLease? = null
  private val programs = ChartDrawPrograms()
  private var text: ChartTextRenderer? = null
  private var markerRenderer: ChartMarkerRenderer? = null
  private var markerFailed = false
  private val contentSlot = VertexSlot()
  private val overlaySlot = VertexSlot()
  private var uploadedContentRevision = -1L
  private var uploadedRevision = -1L

  /** One grow-only VBO; only Java-array uploads use the grow-only staging buffer. */
  private class VertexSlot {
    var buffer = 0
    var hasData = false
    private var gpuCapacityFloats = 0
    private var staging: FloatBuffer? = null

    fun upload(vertices: FloatArray) {
      var data = staging
      if (data == null || data.capacity() < vertices.size) {
        data =
            ByteBuffer.allocateDirect(vertices.size * 4)
                .order(ByteOrder.nativeOrder())
                .asFloatBuffer()
        staging = data
      }
      data.clear()
      data.put(vertices).position(0)
      upload(data, vertices.size)
    }

    fun upload(vertices: ContentVertexBufferLease) {
      upload(vertices.bufferForGl(), vertices.floatCount)
    }

    private fun upload(data: Buffer, floatCount: Int) {
      GLES30.glBindBuffer(GLES30.GL_ARRAY_BUFFER, buffer)
      if (floatCount > gpuCapacityFloats) {
        gpuCapacityFloats = floatCount
        GLES30.glBufferData(
            GLES30.GL_ARRAY_BUFFER,
            floatCount * Float.SIZE_BYTES,
            data,
            GLES30.GL_DYNAMIC_DRAW,
        )
      } else {
        GLES30.glBufferSubData(
            GLES30.GL_ARRAY_BUFFER,
            0,
            floatCount * Float.SIZE_BYTES,
            data,
        )
      }
      hasData = floatCount > 0
    }

    /** GL objects are gone after surface recreation; force the next upload. */
    fun reset() {
      buffer = 0
      gpuCapacityFloats = 0
      hasData = false
    }
  }

  /**
   * Publishes the newest UI-thread frame without queueing stale frames.
   *
   * A metadata-only frame inherits a pending content lease with the same content revision so a
   * crosshair update cannot discard geometry that the GL thread has not uploaded yet.
   */
  fun submit(frame: ChartFrame) {
    var discardedContent: ContentVertexBufferLease? = null
    synchronized(pendingLock) {
      val previous = pendingFrame
      val content =
          frame.contentVertices
              ?: previous?.contentVertices?.takeIf {
                previous.snapshot.contentRevision == frame.snapshot.contentRevision
              }
      pendingFrame =
          if (content === frame.contentVertices) {
            frame
          } else {
            frame.copy(contentVertices = content)
          }
      if (previous?.contentVertices != null && previous.contentVertices !== content) {
        discardedContent = previous.contentVertices
      }
    }
    discardedContent?.release()
  }

  fun clearPending() {
    val discarded =
        synchronized(pendingLock) {
          val frame = pendingFrame
          pendingFrame = null
          frame?.contentVertices
        }
    discarded?.release()
  }

  private fun takePending(): ChartFrame? =
      synchronized(pendingLock) {
        val frame = pendingFrame
        pendingFrame = null
        frame
      }

  override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
    diagnosticsReady = false
    diagnostics?.let { ChartRenderingDiagnostics.surface(it, android.os.Process.myTid(), false) }

    programs.create()
    if (!programs.ready) return
    if (!programs.supportsInstances) onUnsupportedInstances()
    if (text == null) text = resources?.let { ChartTextRenderer(it, canvasFallback) }
    text?.create()
    markerRenderer = null
    val buffers = IntArray(2)
    GLES30.glGenBuffers(2, buffers, 0)
    // Surface (and its EGL context) may have been recreated: previous uploads
    // are gone, so cached revisions must not suppress the next upload.
    contentSlot.reset()
    overlaySlot.reset()
    contentSlot.buffer = buffers[0]
    overlaySlot.buffer = buffers[1]
    uploadedContentRevision = -1L
    uploadedRevision = -1L
    GLES30.glEnable(GLES30.GL_BLEND)
    GLES30.glBlendFunc(GLES30.GL_SRC_ALPHA, GLES30.GL_ONE_MINUS_SRC_ALPHA)
    diagnosticsReady = true
  }

  override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
    GLES30.glViewport(0, 0, width, height)
    diagnostics?.let {
      ChartRenderingDiagnostics.surface(it, android.os.Process.myTid(), diagnosticsReady)
    }
  }

  override fun onDrawFrame(gl: GL10?) {
    val observation = diagnostics?.let(ChartRenderingDiagnostics::beginFrame) ?: 0L
    val pending = takePending()
    val frame = pending?.snapshot ?: renderedSnapshot
    if (pending != null) {
      renderedSnapshot = pending.snapshot
    }
    val bg = frame?.config?.backgroundColor ?: 0xFF100C18.toInt()
    GLES30.glClearColor(
        android.graphics.Color.red(bg) / 255f,
        android.graphics.Color.green(bg) / 255f,
        android.graphics.Color.blue(bg) / 255f,
        android.graphics.Color.alpha(bg) / 255f,
    )
    GLES30.glClear(GLES30.GL_COLOR_BUFFER_BIT)
    if (frame == null || !programs.ready) {
      pending?.contentVertices?.release()
      return
    }

    if (!updateContent(frame, pending?.contentVertices)) return
    updateOverlay(frame)
    drawFrame(frame)
    drawMarkers(frame)
    text?.draw(frame)
    diagnostics?.let { ChartRenderingDiagnostics.finishFrame(it, observation) }
  }

  /**
   * Content geometry changes only with contentRevision, while crosshair-only frames reuse it.
   * Retain the latest lease so an EGL context recreation can repopulate the VBO.
   */
  private fun updateContent(
      frame: ChartSnapshot,
      incoming: ContentVertexBufferLease?,
  ): Boolean {
    var unconsumed = incoming
    try {
      if (uploadedContentRevision == frame.contentRevision) return true
      val content =
          incoming?.takeIf { it.contentRevision == frame.contentRevision }
              ?: currentContent?.takeIf { it.contentRevision == frame.contentRevision }
      if (content == null) {
        Log.e(TAG, "Missing content buffer for revision ${frame.contentRevision}")
        return false
      }
      if (content.floatCount > 0) {
        contentSlot.upload(content)
      } else {
        contentSlot.hasData = false
      }
      if (content === incoming) {
        val previousContent = currentContent
        currentContent = content
        unconsumed = null
        previousContent?.release()
      }
      uploadedContentRevision = frame.contentRevision
      return true
    } finally {
      unconsumed?.release()
    }
  }

  private fun drawMarkers(frame: ChartSnapshot) {
    val content = currentContent ?: return
    if (content.markerCount == 0 || markerFailed || frame.needsCanvasLabels()) return
    try {
      val renderer = markerRenderer ?: ChartMarkerRenderer().also { markerRenderer = it }
      renderer.draw(frame, content)
    } catch (_: LabelFallback) {
      Log.w(TAG, "Using Canvas for chart markers")
      markerFailed = true
      markerFallback()
    }
  }

  private fun updateOverlay(frame: ChartSnapshot) {
    if (uploadedRevision == frame.revision) return
    if (frame.overlayVertices.isNotEmpty()) {
      overlaySlot.upload(frame.overlayVertices)
    } else {
      overlaySlot.hasData = false
    }
    uploadedRevision = frame.revision
  }

  private fun drawFrame(frame: ChartSnapshot) {
    if (!contentSlot.hasData && !overlaySlot.hasData && frame.crosshairInstances == null) return
    GLES30.glEnableVertexAttribArray(0)
    GLES30.glEnableVertexAttribArray(1)
    if (contentSlot.hasData) {
      GLES30.glBindBuffer(GLES30.GL_ARRAY_BUFFER, contentSlot.buffer)
      programs.drawContent(frame, checkNotNull(currentContent))
    }
    if (overlaySlot.hasData) {
      GLES30.glBindBuffer(GLES30.GL_ARRAY_BUFFER, overlaySlot.buffer)
      programs.triangles(frame, 0, frame.overlayVertices.size / 6)
    }
    GLES30.glDisableVertexAttribArray(0)
    GLES30.glDisableVertexAttribArray(1)
    frame.crosshairInstances?.let { programs.drawCrosshair(frame, it) }
  }

  companion object {
    private const val TAG = "TradingCharts"
  }
}
