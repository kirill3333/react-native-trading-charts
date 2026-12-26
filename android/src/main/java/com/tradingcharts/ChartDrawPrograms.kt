package com.tradingcharts

import android.opengl.GLES30
import android.util.Log
import java.nio.ByteBuffer

// PrimitiveKind tags and PackedDrawBatch fields are shared with the C++ engine and JNI.
private const val TRIANGLES = 0
private const val RING = 1
private const val PALETTE_RECT = 2
private const val CANDLE = 3
private const val STROKE = 4
private const val SDF_CANDLE = 5
private const val FILL_SPAN = 6
private const val TAG = "TradingCharts"

/** Owned by the GL thread. Recreate all program and uniform handles with the EGL context. */
internal class ChartDrawPrograms {
  private class Program(val id: Int) {
    val viewport = location("uViewport")
    val first = location("uFirst")
    val second = location("uSecond")
    val clip = location("uClip")
    val stroke = location("uStroke")
    val third = location("uThird")
    val fourth = location("uFourth")

    private fun location(name: String) = if (id == 0) -1 else GLES30.glGetUniformLocation(id, name)

    fun bind(frame: ChartSnapshot) {
      GLES30.glUseProgram(id)
      GLES30.glUniform2f(viewport, frame.width, frame.height)
    }
  }

  private var triangle = Program(0)
  private var ring = Program(0)
  private var rect = Program(0)
  private var candle = Program(0)
  private var sdfCandle = Program(0)
  private var stroke = Program(0)
  private var fill = Program(0)
  private var crosshair = Program(0)

  val ready
    get() = triangle.id != 0

  val supportsInstances
    get() =
        ring.id != 0 &&
            rect.id != 0 &&
            candle.id != 0 &&
            stroke.id != 0 &&
            sdfCandle.id != 0 &&
            fill.id != 0 &&
            crosshair.id != 0

  fun create() {
    triangle = link(TRIANGLE_VERTEX, COLOR_FRAGMENT)
    ring = link(RING_VERTEX, RING_FRAGMENT)
    rect = link(RECT_VERTEX, COLOR_FRAGMENT)
    fill = link(FILL_VERTEX, COLOR_FRAGMENT)
    crosshair = link(CROSSHAIR_VERTEX, COLOR_FRAGMENT)
    sdfCandle = link(SDF_CANDLE_VERTEX, SDF_CANDLE_FRAGMENT)
    candle = link(CANDLE_VERTEX, COLOR_FRAGMENT)
    stroke = link(STROKE_VERTEX, STROKE_FRAGMENT)
  }

  fun drawCrosshair(frame: ChartSnapshot, lines: FloatArray) {
    if (crosshair.id == 0) return
    crosshair.bind(frame)
    GLES30.glUniform4fv(crosshair.first, 1, lines, 0)
    GLES30.glUniform4fv(crosshair.second, 1, lines, 4)
    GLES30.glUniform4fv(crosshair.third, 1, lines, 8)
    // Attribute 1 is disabled. Keep the triangle shader's color input and
    // interpolation precision without uploading a color for each vertex.
    GLES30.glVertexAttrib4f(1, lines[12], lines[13], lines[14], lines[15])
    val count = (lines[8] + lines[9]).toInt()
    GLES30.glDrawArraysInstanced(GLES30.GL_TRIANGLE_STRIP, 0, 4, count)
  }

  fun drawContent(frame: ChartSnapshot, content: ContentVertexBufferLease) {
    val commands = content.commands()
    var offset = content.floatCount * Float.SIZE_BYTES
    while (offset < content.byteCount) {
      drawBatch(frame, commands, offset)
      offset += DRAW_BATCH_BYTES
    }
  }

  private fun instanceProgram(kind: Int): Program =
      when (kind) {
        RING -> ring
        CANDLE -> candle
        SDF_CANDLE -> sdfCandle
        STROKE -> stroke
        PALETTE_RECT -> rect
        FILL_SPAN -> fill
        else -> error("Invalid native primitive $kind")
      }

  private fun drawBatch(frame: ChartSnapshot, commands: ByteBuffer, offset: Int) {
    val kind = commands.getInt(offset)
    val start = commands.getInt(offset + 4) * Float.SIZE_BYTES
    val count = commands.getInt(offset + 8)
    if (kind == TRIANGLES) {
      triangles(frame, start, count)
      return
    }
    val program = instanceProgram(kind)
    // A failed shader triggers a new triangle-only snapshot on the UI thread.
    if (program.id == 0) return
    program.bind(frame)
    uniform(program.first, commands, offset + 12)
    uniform(program.second, commands, offset + 28)
    when (kind) {
      RING -> attributes(start, 2, 4)
      SDF_CANDLE -> {
        attributes(start, 4, 4, 4)
        GLES30.glEnableVertexAttribArray(2)
        GLES30.glVertexAttribPointer(
            2,
            4,
            GLES30.GL_FLOAT,
            false,
            12 * Float.SIZE_BYTES,
            start + 8 * Float.SIZE_BYTES,
        )
        GLES30.glVertexAttribDivisor(2, 1)
        uniform(program.clip, commands, offset + 44)
      }
      CANDLE -> attributes(start, 4, 4)
      STROKE -> {
        attributes(start, 4, 4)
        uniform(program.clip, commands, offset + 44)
        uniform(program.stroke, commands, offset + 60)
      }
      FILL_SPAN -> {
        attributes(start, 3, 3)
        uniform(program.clip, commands, offset + 44)
      }
      PALETTE_RECT -> {
        attributes(start, 4, 1)
        uniform(program.third, commands, offset + 44)
        uniform(program.fourth, commands, offset + 60)
      }
    }
    GLES30.glVertexAttribDivisor(0, 1)
    GLES30.glVertexAttribDivisor(1, 1)
    if (kind == FILL_SPAN) {
      GLES30.glDrawArraysInstanced(GLES30.GL_TRIANGLES, 0, 6, count)
    } else if (kind == CANDLE || kind == SDF_CANDLE) {
      GLES30.glDrawArraysInstanced(GLES30.GL_TRIANGLES, 0, 12, count)
      if (kind == SDF_CANDLE) GLES30.glDisableVertexAttribArray(2)
    } else {
      GLES30.glDrawArraysInstanced(GLES30.GL_TRIANGLE_STRIP, 0, 4, count)
    }
  }

  fun triangles(frame: ChartSnapshot, start: Int, count: Int) {
    triangle.bind(frame)
    attributes(start, 2, 4)
    GLES30.glVertexAttribDivisor(0, 0)
    GLES30.glVertexAttribDivisor(1, 0)
    GLES30.glDrawArrays(GLES30.GL_TRIANGLES, 0, count)
  }

  private fun attributes(start: Int, position: Int, color: Int, extra: Int = 0) {
    val stride = (position + color + extra) * Float.SIZE_BYTES
    GLES30.glVertexAttribPointer(0, position, GLES30.GL_FLOAT, false, stride, start)
    GLES30.glVertexAttribPointer(
        1,
        color,
        GLES30.GL_FLOAT,
        false,
        stride,
        start + position * Float.SIZE_BYTES,
    )
  }

  private fun uniform(location: Int, commands: ByteBuffer, offset: Int) {
    GLES30.glUniform4f(
        location,
        commands.getFloat(offset),
        commands.getFloat(offset + 4),
        commands.getFloat(offset + 8),
        commands.getFloat(offset + 12),
    )
  }

  private fun link(vertex: String, fragment: String) = Program(linkChartProgram(vertex, fragment))
}

internal fun linkChartProgram(vertex: String, fragment: String): Int {
  val vs = compile(GLES30.GL_VERTEX_SHADER, vertex)
  val fs = compile(GLES30.GL_FRAGMENT_SHADER, fragment)
  var id = 0
  if (vs != 0 && fs != 0) {
    id = GLES30.glCreateProgram()
    GLES30.glAttachShader(id, vs)
    GLES30.glAttachShader(id, fs)
    GLES30.glLinkProgram(id)
    val status = IntArray(1)
    GLES30.glGetProgramiv(id, GLES30.GL_LINK_STATUS, status, 0)
    if (status[0] == 0) {
      Log.e(TAG, "GLES program link failed: ${GLES30.glGetProgramInfoLog(id)}")
      GLES30.glDeleteProgram(id)
      id = 0
    }
  }
  if (vs != 0) GLES30.glDeleteShader(vs)
  if (fs != 0) GLES30.glDeleteShader(fs)
  return id
}

private fun compile(type: Int, source: String): Int {
  val shader = GLES30.glCreateShader(type)
  GLES30.glShaderSource(shader, source)
  GLES30.glCompileShader(shader)
  val status = IntArray(1)
  GLES30.glGetShaderiv(shader, GLES30.GL_COMPILE_STATUS, status, 0)
  if (status[0] == 0) {
    Log.e(TAG, "GLES shader compile failed: ${GLES30.glGetShaderInfoLog(shader)}")
    GLES30.glDeleteShader(shader)
    return 0
  }
  return shader
}

private const val VERTEX_HEADER =
    """#version 300 es
uniform vec2 uViewport;
out vec4 vColor;
vec4 project(vec2 point) {
  vec2 p = point / max(uViewport, vec2(1.0));
  return vec4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0);
}
"""

private const val TRIANGLE_VERTEX =
    VERTEX_HEADER +
        """
layout(location = 0) in vec2 aPosition;
layout(location = 1) in vec4 aColor;
void main() {
  gl_Position = project(aPosition);
  vColor = aColor;
}
"""

private const val CROSSHAIR_VERTEX =
    VERTEX_HEADER +
        """
layout(location = 1) in vec4 aColor;
uniform vec4 uFirst, uSecond, uThird;
void main() {
  bool vertical = gl_InstanceID < int(uThird.x);
  vec4 axis = vertical ? uFirst : uSecond;
  int segment = vertical ? gl_InstanceID : gl_InstanceID - int(uThird.x);
  float start = axis.z + float(segment) * uThird.w;
  float end = uThird.w == 0.0 ? axis.w : min(start + uThird.z, axis.w);
  vec4 bounds = vertical ? vec4(axis.x, start, axis.y, end)
                         : vec4(start, axis.x, end, axis.y);
  gl_Position = project(vec2(gl_VertexID < 2 ? bounds.z : bounds.x,
                             (gl_VertexID & 1) != 0 ? bounds.w : bounds.y));
  vColor = aColor;
}
"""

private const val STROKE_VERTEX =
    VERTEX_HEADER +
        """
layout(location = 0) in vec4 aEndpoints;
layout(location = 1) in vec4 aBasis;
uniform vec4 uStroke;
out vec2 vPoint;
out float vEdge;
void main() {
  int v = gl_VertexID;
  vec2 a = aEndpoints.xy;
  vec2 b = aEndpoints.zw;
  float width = uStroke.x;
  float extent = width + uStroke.y;
  if (aBasis.w != 8.0) { // kStrokeSegmentTag
    // Strip order: first ray, shared ray, center, last ray.
    vec2 ray = v == 0 ? b : (v == 1 ? aBasis.xy : aBasis.zw);
    vEdge = v == 2 ? 0.0 : extent;
    vPoint = a + ray * vEdge;
  } else {
    bool cap = aBasis.z != 0.0;
    float side = (v & 1) == 1 ? -1.0 : 1.0;
    vPoint = (v < 2 ? a : b) + aBasis.xy * (side * (cap ? width : extent));
    vEdge = cap ? (v < 2 ? width : extent) : side * extent;
  }
  gl_Position = project(vPoint);
}
"""

private const val STROKE_FRAGMENT =
    """#version 300 es
precision highp float;
uniform vec4 uFirst;
uniform vec4 uSecond;
uniform vec4 uClip;
uniform vec4 uStroke;
in vec2 vPoint;
in float vEdge;
out vec4 fragmentColor;
void main() {
  if (any(lessThan(vPoint,uClip.xy)) || any(greaterThanEqual(vPoint,uClip.zw))) discard;
  vec4 color = uFirst;
  if (uStroke.z == 1.0) {
    float t = clamp((vPoint.y-uClip.y)/(uClip.w-uClip.y),0.0,1.0);
    color = mix(color,uSecond,t);
  } else if (uStroke.z == 2.0 && vPoint.y >= uStroke.w) {
    color = uSecond;
  }
  float d = abs(vEdge) - uStroke.x;
  if (uStroke.y > 0.0) color.a *= clamp(1.0 - d/uStroke.y,0.0,1.0);
  fragmentColor = color;
}
"""

private const val SDF_CANDLE_VERTEX =
    VERTEX_HEADER +
        """
layout(location = 0) in vec4 aWick;
layout(location = 1) in vec4 aBody;
layout(location = 2) in vec4 aShape;
uniform vec4 uFirst;
uniform vec4 uSecond;
uniform vec4 uClip;
out vec2 vPoint;
flat out vec4 vBody;
flat out vec4 vShape;
void main() {
  vBody = vec4(aBody.x, min(aBody.y,aBody.w), aBody.z, max(aBody.y,aBody.w));
  vColor = aBody.y >= aBody.w ? uFirst : uSecond;
  bool wick = gl_VertexID < 6;
  vec4 bounds = wick ? aWick : vBody;
  if (!wick) bounds.w = min(bounds.w, uClip.w);
  vShape = vec4(aShape.xyz, wick ? aShape.w : -1.0);
  int v = gl_VertexID % 6;
  vPoint = vec2((v == 1 || v == 2 || v == 4) ? bounds.z : bounds.x,
                (v == 2 || v >= 4) ? bounds.w : bounds.y);
  gl_Position = project(vPoint);
}
"""

private const val SDF_CANDLE_FRAGMENT =
    """#version 300 es
precision highp float;
in vec4 vColor;
in vec2 vPoint;
flat in vec4 vBody;
flat in vec4 vShape;
out vec4 fragmentColor;
// Signed distances to the axis edges and the chords of one corner.
// Fold the quadrant at 45 degrees so at most two chord normals remain.
float candleDistance(vec2 p, vec2 extent, float radius, float segments) {
  vec2 d = abs(p) - extent;
  float edge = max(d.x, d.y);
  if (radius <= 0.0) return edge;
  vec2 q = vec2(edge, min(d.x,d.y)) + radius;
  if (segments == 1.0) return max(edge, (q.x + q.y - radius) * 0.70710678);
  if (segments == 2.0) return max(edge, dot(q,vec2(0.92387953,0.38268343)) - radius*0.92387953);
  if (segments == 3.0) {
    float chord = max(dot(q,vec2(0.96592583,0.25881905)), (q.x+q.y)*0.70710678);
    return max(edge, chord - radius*0.96592583);
  }
  float chord = max(dot(q,vec2(0.98078528,0.19509032)), dot(q,vec2(0.83146961,0.55557023)));
  return max(edge, chord - radius*0.98078528);
}
void main() {
  if (vShape.w >= 0.0) {
    if (vShape.w > 0.0 && vPoint.y >= vBody.y && vPoint.y < vBody.w) discard;
  } else {
    vec2 extent = (vBody.zw - vBody.xy) * 0.5;
    vec2 p = vPoint - (vBody.zw + vBody.xy) * 0.5;
    float r = vShape.x, n = vShape.y, inset = vShape.z;
    if (candleDistance(p, extent, r, n) > 0.0) discard;
    if (inset > 0.0 && candleDistance(p, extent-inset, r-inset, n) < 0.0) discard;
  }
  fragmentColor = vColor;
}
"""

private const val CANDLE_VERTEX =
    VERTEX_HEADER +
        """
layout(location = 0) in vec4 aWick;
layout(location = 1) in vec4 aBody;
uniform vec4 uFirst;
uniform vec4 uSecond;
void main() {
  // Two ordered quads with the same TL-BR diagonal as the CPU triangle path.
  float openY = aBody.y, closeY = aBody.w;
  vec4 bounds = gl_VertexID < 6 ? aWick
      : vec4(aBody.x, min(openY, closeY), aBody.z, max(openY, closeY));
  int v = gl_VertexID % 6;
  vec2 point = vec2((v == 1 || v == 2 || v == 4) ? bounds.z : bounds.x,
                    (v == 2 || v >= 4) ? bounds.w : bounds.y);
  gl_Position = project(point);
  vColor = openY >= closeY ? uFirst : uSecond;
}
"""

private const val FILL_VERTEX =
    VERTEX_HEADER +
        """
layout(location = 0) in vec3 aLeft;
layout(location = 1) in vec3 aRight;
uniform vec4 uFirst;
uniform vec4 uSecond;
uniform vec4 uClip;
void main() {
  // Preserve the exact vertex order of both CPU triangles. Reordering a
  // triangle in a strip can round its interpolated color differently on GLES.
  bool right = gl_VertexID == 1 || gl_VertexID == 2 || gl_VertexID == 4;
  vec3 col = right ? aRight : aLeft;
  bool edge = gl_VertexID == 2 || gl_VertexID >= 4;
  float y = edge ? col.z : col.y;
  gl_Position = project(vec2(col.x, y));
  if (uClip.z != 0.0) {
    vColor = edge ? uSecond : uFirst;
  } else {
    float t = uClip.y > uClip.x ? (y - uClip.x) / (uClip.y - uClip.x) : 0.0;
    vColor = uFirst + (uSecond - uFirst) * t;
  }
}
"""

private const val RECT_VERTEX =
    VERTEX_HEADER +
        """
layout(location = 0) in vec4 aBounds;
layout(location = 1) in float aPalette;
uniform vec4 uFirst;
uniform vec4 uSecond;
uniform vec4 uThird;
uniform vec4 uFourth;
void main() {
  // TR, BR, TL, BL preserves the diagonal of the triangle fallback.
  vec2 p = vec2(gl_VertexID < 2 ? aBounds.z : aBounds.x,
                (gl_VertexID & 1) == 1 ? aBounds.w : aBounds.y);
  gl_Position = project(p);
  vColor = aPalette < 2.0 ? (aPalette == 0.0 ? uFirst : uSecond)
                          : (aPalette == 2.0 ? uThird : uFourth);
}
"""

private const val COLOR_FRAGMENT =
    """#version 300 es
precision mediump float;
in vec4 vColor;
out vec4 fragmentColor;
void main() { fragmentColor = vColor; }
"""

private const val RING_VERTEX =
    VERTEX_HEADER +
        """
layout(location = 0) in vec2 aCenter;
layout(location = 1) in vec4 aColor;
uniform vec4 uFirst;
uniform vec4 uSecond;
out vec2 vLocal;
void main() {
  vec2 corner = vec2((gl_VertexID & 1) == 1 ? 1.0 : -1.0, gl_VertexID < 2 ? -1.0 : 1.0);
  vec2 point = clamp(aCenter + corner * (uSecond.y + uSecond.z), uFirst.xy, uFirst.zw);
  gl_Position = project(point);
  vLocal = point - aCenter;
  vColor = aColor;
}
"""

private const val RING_FRAGMENT =
    """#version 300 es
precision highp float;
uniform vec4 uSecond;
in vec2 vLocal;
in vec4 vColor;
out vec4 fragmentColor;
void main() {
  float r = length(vLocal);
  float d = max(uSecond.x - r, r - uSecond.y);
  float coverage = clamp(1.0 - d / uSecond.z, 0.0, 1.0);
  fragmentColor = vec4(vColor.rgb, vColor.a * coverage);
}
"""
