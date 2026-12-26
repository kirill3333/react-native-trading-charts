package com.tradingcharts

import android.content.res.Resources
import android.opengl.GLES30
import android.util.Log

/** All mutable layout, atlas and VBO state belongs to the GLSurfaceView render thread. */
internal class ChartTextRenderer(resources: Resources, private val fallback: () -> Unit) {
  private val layout = ChartLabelLayout(resources)
  private val atlas = ChartGlyphAtlas()
  private val batch = ChartGlyphBatch(atlas)
  private val buffer = IntArray(1)
  private val vao = IntArray(1)
  private var capacity = 0
  private var program = 0
  private var viewport = -1
  private var config: ChartConfig? = null
  private var revision = -1L
  private var axisRevision = -1L
  private var axisBytes = 0
  private var instances = 0
  private var failed = false

  fun create() {
    if (failed) return
    revision = -1L
    axisRevision = -1L
    capacity = 0
    program = linkChartProgram(LABEL_VERTEX, LABEL_FRAGMENT)
    if (program == 0) return disable()
    viewport = GLES30.glGetUniformLocation(program, "uViewport")
    GLES30.glGenBuffers(1, buffer, 0)
    try {
      atlas.create()
      createVertexArray()
    } catch (_: LabelFallback) {
      disable()
    }
  }

  private fun disable() {
    failed = true
    Log.w("TradingCharts", "Using Canvas for chart text")
    fallback()
  }

  fun draw(frame: ChartSnapshot) {
    if (failed || frame.needsCanvasLabels()) return
    atlas.bind()
    GLES30.glBindBuffer(GLES30.GL_ARRAY_BUFFER, buffer[0])
    if (revision != frame.revision || config !== frame.config) {
      try {
        prepare(frame)
      } catch (_: LabelFallback) {
        return disable()
      }
    }
    if (instances == 0) return
    GLES30.glUseProgram(program)
    GLES30.glUniform2f(viewport, frame.width, frame.height)
    GLES30.glBindVertexArray(vao[0])
    GLES30.glDrawArraysInstanced(GLES30.GL_TRIANGLE_STRIP, 0, 4, instances)
    GLES30.glBindVertexArray(0)
  }

  // This VAO retains its VBO and divisors. Plot programs use the default VAO.
  private fun createVertexArray() {
    GLES30.glGenVertexArrays(1, vao, 0)
    if (vao[0] == 0 || buffer[0] == 0) throw LabelFallback()
    GLES30.glBindVertexArray(vao[0])
    GLES30.glBindBuffer(GLES30.GL_ARRAY_BUFFER, buffer[0])
    for (attribute in 0..2) {
      GLES30.glEnableVertexAttribArray(attribute)
      GLES30.glVertexAttribDivisor(attribute, 1)
    }
    GLES30.glVertexAttribPointer(0, 4, GLES30.GL_FLOAT, false, LABEL_STRIDE, 0)
    GLES30.glVertexAttribPointer(1, 2, GLES30.GL_FLOAT, false, LABEL_STRIDE, 16)
    GLES30.glVertexAttribPointer(2, 4, GLES30.GL_UNSIGNED_BYTE, true, LABEL_STRIDE, 24)
    GLES30.glBindVertexArray(0)
    if (GLES30.glGetError() != GLES30.GL_NO_ERROR) throw LabelFallback()
  }

  private fun prepare(frame: ChartSnapshot) {
    if (config !== frame.config) {
      config = frame.config
      invalidateAtlas()
    }
    try {
      build(frame)
    } catch (_: AtlasFull) {
      // Never reuse an atlas slot while an earlier instance in this batch references it.
      // Rebuild from the first label; if a single frame cannot fit, use Canvas.
      invalidateAtlas()
      try {
        build(frame)
      } catch (_: AtlasFull) {
        throw LabelFallback()
      }
    }
    revision = frame.revision
  }

  private fun invalidateAtlas() {
    atlas.reset()
    axisRevision = -1L
  }

  private fun build(frame: ChartSnapshot) {
    val reuse = frame.contentRevision == axisRevision
    val start = if (reuse) axisBytes else 0
    val records = batch.instances
    records.begin(start)
    if (!reuse) {
      layout.axes(batch, frame)
      axisBytes = records.bytes
      axisRevision = frame.contentRevision
    }
    layout.labels(batch, frame)
    val bytes = records.bytes
    instances = bytes / LABEL_STRIDE
    val grow = bytes > capacity
    if (grow) {
      capacity = records.capacity
      GLES30.glBufferData(GLES30.GL_ARRAY_BUFFER, capacity, null, GLES30.GL_DYNAMIC_DRAW)
    }
    val offset = if (grow) 0 else start
    if (bytes > offset) {
      GLES30.glBufferSubData(GLES30.GL_ARRAY_BUFFER, offset, bytes - offset, records.stage(offset))
    }
  }
}

private const val LABEL_VERTEX =
    """#version 300 es
layout(location=0) in vec4 aRect;
layout(location=1) in vec2 aUV;
layout(location=2) in vec4 aColor;
uniform vec2 uViewport;
out vec2 vLocal;
flat out vec2 vHalf;
flat out vec2 vUV;
flat out vec4 vColor;
void main() {
  vec2 corner = vec2(gl_VertexID & 1, gl_VertexID >> 1);
  vHalf = aRect.zw * 0.5;
  vUV = aUV;
  vColor = aColor.bgra;
  vec2 pad = aUV.x < 0.0 ? vec2(0.5) : vec2(0.0);
  vLocal = mix(-pad,aRect.zw+pad,corner);
  vec2 p = (aRect.xy + vLocal) / max(uViewport, vec2(1.0));
  gl_Position = vec4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0);
}
"""

private const val LABEL_FRAGMENT =
    """#version 300 es
precision highp float;
uniform sampler2D uAtlas;
in vec2 vLocal;
flat in vec2 vHalf;
flat in vec2 vUV;
flat in vec4 vColor;
out vec4 outputColor;
float coverage(vec2 edge, float radius) {
  vec2 q = edge + radius;
  float distanceToEdge = length(max(q,0.0)) + min(max(q.x,q.y),0.0) - radius;
  return clamp(0.5 - distanceToEdge,0.0,1.0);
}
void main() {
  float mask;
  if (vUV.x >= 0.0) {
    mask = texelFetch(uAtlas,ivec2(vUV + vLocal),0).r;
  } else {
    float radius = min(-vUV.x-1.0,min(vHalf.x,vHalf.y));
    vec2 edge = abs(vLocal - vHalf) - vHalf;
    mask = coverage(edge,radius);
    if (vUV.y > 0.0) mask -= coverage(edge+vUV.y,max(0.0,radius-vUV.y));
  }
  outputColor = vec4(vColor.rgb, vColor.a * mask);
}
"""
