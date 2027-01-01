package com.tradingcharts

import android.opengl.GLES30
import android.opengl.GLUtils
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.math.roundToInt

/** One GL thread and context. Only new styles rasterize. A moving badge costs six floats. */
internal class ChartMarkerRenderer {
  private class Tile(val width: Int, val height: Int, val u: Int, val v: Int)

  private val program = linkChartProgram(MARKER_VERTEX, MARKER_FRAGMENT)
  private val viewport = GLES30.glGetUniformLocation(program, "uViewport")
  private val texture = IntArray(1)
  private val buffer = IntArray(1)
  private val vao = IntArray(1)
  private val shelf = GlyphShelf(SIDE)
  private val tiles = HashMap<ChartMarkerOverlay.Badge, Tile>()
  private var staging = ByteBuffer.allocateDirect(0)
  private var previous = -1L

  init {
    if (program == 0) throw LabelFallback()
    GLES30.glGenTextures(1, texture, 0)
    bindTexture()
    GLES30.glTexStorage2D(GLES30.GL_TEXTURE_2D, 1, GLES30.GL_RGBA8, SIDE, SIDE)
    GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_MIN_FILTER, GLES30.GL_NEAREST)
    GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_MAG_FILTER, GLES30.GL_NEAREST)
    GLES30.glGenBuffers(1, buffer, 0)
    GLES30.glGenVertexArrays(1, vao, 0)
    GLES30.glBindVertexArray(vao[0])
    GLES30.glBindBuffer(GLES30.GL_ARRAY_BUFFER, buffer[0])
    for (attribute in 0..1) {
      GLES30.glEnableVertexAttribArray(attribute)
      GLES30.glVertexAttribDivisor(attribute, 1)
    }
    GLES30.glVertexAttribPointer(0, 4, GLES30.GL_FLOAT, false, STRIDE, 0)
    GLES30.glVertexAttribPointer(1, 2, GLES30.GL_FLOAT, false, STRIDE, 16)
    GLES30.glBindVertexArray(0)
    if (GLES30.glGetError() != GLES30.GL_NO_ERROR) throw LabelFallback()
  }

  private fun bindTexture() {
    GLES30.glActiveTexture(GLES30.GL_TEXTURE0)
    GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, texture[0])
  }

  fun draw(frame: ChartSnapshot, content: ContentVertexBufferLease) {
    bindTexture()
    if (previous != content.contentRevision) {
      upload(content)
      previous = content.contentRevision
    }
    GLES30.glUseProgram(program)
    GLES30.glUniform2f(viewport, frame.width, frame.height)
    GLES30.glBindVertexArray(vao[0])
    // Android ARGB_8888 bitmaps already have premultiplied RGB.
    GLES30.glBlendFunc(GLES30.GL_ONE, GLES30.GL_ONE_MINUS_SRC_ALPHA)
    GLES30.glDrawArraysInstanced(GLES30.GL_TRIANGLE_STRIP, 0, 4, content.markerCount)
    GLES30.glBlendFunc(GLES30.GL_SRC_ALPHA, GLES30.GL_ONE_MINUS_SRC_ALPHA)
    GLES30.glBindVertexArray(0)
  }

  private fun upload(content: ContentVertexBufferLease) {
    GLES30.glBindBuffer(GLES30.GL_ARRAY_BUFFER, buffer[0])
    val bytes = content.markerCount * STRIDE
    if (staging.capacity() < bytes) {
      val capacity = maxOf(bytes, staging.capacity() * 2, STRIDE * 16)
      staging = ByteBuffer.allocateDirect(capacity).order(ByteOrder.nativeOrder())
      GLES30.glBufferData(GLES30.GL_ARRAY_BUFFER, capacity, null, GLES30.GL_DYNAMIC_DRAW)
      if (GLES30.glGetError() != GLES30.GL_NO_ERROR) throw LabelFallback()
    }
    try {
      build(content)
    } catch (_: AtlasFull) {
      // Repack the entire visible batch before drawing. Never overwrite a referenced tile.
      tiles.clear()
      shelf.reset()
      try {
        build(content)
      } catch (_: AtlasFull) {
        throw LabelFallback()
      }
    }
    staging.flip()
    GLES30.glBufferSubData(GLES30.GL_ARRAY_BUFFER, 0, bytes, staging)
  }

  private fun build(content: ContentVertexBufferLease) {
    staging.clear()
    val points = content.markersForGl()
    val icons = checkNotNull(content.markerIcons)
    for (index in 0 until content.markerCount) {
      val offset = index * 3
      val style = icons.style(points[offset].toInt())
      val tile = tiles[style] ?: raster(icons, style).also { tiles[style] = it }
      staging.putFloat((points[offset + 1] - tile.width * 0.5).roundToInt().toFloat())
      staging.putFloat((points[offset + 2] - tile.height * 0.5).roundToInt().toFloat())
      staging.putFloat(tile.width.toFloat()).putFloat(tile.height.toFloat())
      staging.putFloat(tile.u.toFloat()).putFloat(tile.v.toFloat())
    }
  }

  private fun raster(icons: MarkerIcons, style: ChartMarkerOverlay.Badge): Tile {
    val bitmap = icons.drawBadge(style)
    val location = shelf.reserve(bitmap.width, bitmap.height)
    if (location < 0) throw AtlasFull()
    val tile = Tile(bitmap.width, bitmap.height, location % SIDE, location / SIDE)
    GLUtils.texSubImage2D(GLES30.GL_TEXTURE_2D, 0, tile.u, tile.v, bitmap)
    if (GLES30.glGetError() != GLES30.GL_NO_ERROR) throw LabelFallback()
    return tile
  }

  private companion object {
    const val SIDE = 1024
    const val STRIDE = 6 * Float.SIZE_BYTES
  }
}

private const val MARKER_VERTEX =
    """#version 300 es
layout(location=0) in vec4 aRect;
layout(location=1) in vec2 aOrigin;
uniform vec2 uViewport;
out highp vec2 vTexel;
void main() {
  vec2 local = vec2(gl_VertexID & 1, gl_VertexID >> 1) * aRect.zw;
  vec2 point = (aRect.xy + local) / max(uViewport, vec2(1.0));
  gl_Position = vec4(point.x * 2.0 - 1.0, 1.0 - point.y * 2.0, 0.0, 1.0);
  vTexel = aOrigin + local;
}
"""

private const val MARKER_FRAGMENT =
    """#version 300 es
precision highp float;
in highp vec2 vTexel;
uniform sampler2D uAtlas;
out vec4 outputColor;
void main() {
  outputColor = texelFetch(uAtlas, ivec2(vTexel), 0);
}
"""
