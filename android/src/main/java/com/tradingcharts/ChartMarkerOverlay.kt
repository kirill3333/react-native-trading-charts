package com.tradingcharts

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RectF
import android.graphics.Typeface
import android.util.Base64
import android.util.LruCache
import android.view.View
import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.WritableMap
import com.facebook.react.uimanager.events.Event
import kotlin.math.abs
import kotlin.math.max
import kotlin.math.min
import kotlin.math.roundToInt
import org.json.JSONArray

internal class MarkerPressEvent(
    surface: Int,
    view: Int,
    private val item: ChartMarkerOverlay.Item,
) : Event<MarkerPressEvent>(surface, view) {
  override fun getEventName() = "topMarkerPress"

  override fun canCoalesce() = false

  override fun getEventData(): WritableMap =
      Arguments.createMap().apply {
        putDouble("timestamp", item.timestamp)
        putString("idsJson", item.idsJson)
      }
}

internal class ChartMarkerOverlay(context: Context, data: JSONArray) : View(context) {
  data class Item(
      val timestamp: Double,
      val below: Boolean,
      val idsJson: String,
      val style: Badge,
      val priority: Double = 0.0,
      val events: JSONArray? = null,
  )

  data class Badge(
      val label: String,
      val color: Int,
      val image: String,
      val avatars: List<String>,
      val border: Int?,
      val scale: Float,
      val direction: String,
  ) {
    val vertical = avatars.isNotEmpty() && direction != "right"
    // Match the engine's raster bounds. Larger groups use tighter overlap.
    private val steps = (avatars.size - 2).coerceIn(0, 10)
    val span = if (avatars.isEmpty()) 22 else 42 + 12 * steps
    val width = (if (vertical) 22 else span) * scale
    val height = (if (vertical) span else 22) * scale
    val layout =
        when {
          avatars.isEmpty() -> 0.0
          vertical -> 4.0 + 8 * steps
          else -> 2.0 + 8 * steps
        }
  }

  private val items =
      Array(data.length()) { index ->
        val item = data.getJSONObject(index)
        Item(
            item.getDouble("timestamp"),
            item.getBoolean("below"),
            item.getString("idsJson"),
            Badge(
                item.getString("label"),
                item.getInt("color") or Color.BLACK,
                item.optString("image"),
                item.optJSONArray("avatars")?.let { a ->
                  List(a.length()) { a.getString(it) }
                } ?: emptyList(),
                if (item.isNull("borderColor")) null else item.getInt("borderColor") or Color.BLACK,
                item.optDouble("scale", 1.0).toFloat(),
                item.optString("stackDirection", "right"),
            ),
            item.optDouble("priority", 0.0),
            item.optJSONArray("points"),
        )
      }
  val anchors: DoubleArray
    get() =
        DoubleArray(items.sumOf { it.events?.length() ?: 1 } * 9).also { array ->
          var offset = 0
          items.forEachIndexed { i, item ->
            repeat(item.events?.length() ?: 1) { n ->
              val event = item.events?.getJSONArray(n)
              array[offset++] = item.timestamp
              array[offset++] = (if (item.below) 1.0 else 0.0) + item.style.layout
              array[offset++] = item.style.scale.toDouble()
              array[offset++] = i.toDouble()
              array[offset++] = item.priority
              array[offset++] = event?.getDouble(0) ?: item.timestamp
              array[offset++] = event?.getDouble(1) ?: 0.0
              array[offset++] = event?.getDouble(2) ?: 0.0
              array[offset++] = event?.getDouble(3) ?: 0.0
            }
          }
        }

  private val density = resources.displayMetrics.density
  private val cache =
      object : LruCache<Badge, Bitmap>(8 * 1024 * 1024) {
        override fun sizeOf(key: Badge, value: Bitmap) = value.byteCount
      }
  private var points = DoubleArray(48)
  private var count = 0

  private val icons = MarkerIcons(items, density)

  fun useCanvas(enabled: Boolean) {
    val next = if (enabled) VISIBLE else INVISIBLE
    if (visibility != next) visibility = next
  }

  fun update(snapshot: Long, content: ContentVertexBufferLease) {
    count = ChartEngineNative.nativeCopyMarkers(snapshot, points)
    if (count < 0) {
      points = DoubleArray(-count * 3)
      count = ChartEngineNative.nativeCopyMarkers(snapshot, points)
    }
    content.setMarkers(icons, points, count)
    if (visibility == VISIBLE) invalidate()
  }

  fun hit(x: Float, y: Float): Item? {
    var best = 1.0
    var hit: Item? = null
    for (i in 0 until count) {
      val item = items[points[3 * i].toInt()]
      val radius = 11.0 * item.style.scale
      val reach = max(18.0, radius) * density
      val dx = max(0.0, abs(points[3 * i + 1] - x) - (item.style.width / 2 - radius) * density)
      val dy = max(0.0, abs(points[3 * i + 2] - y) - (item.style.height / 2 - radius) * density)
      val distance = (dx * dx + dy * dy) / (reach * reach)
      if (distance <= best) {
        best = distance
        hit = item
      }
    }
    return hit
  }

  override fun onDraw(canvas: Canvas) {
    for (i in 0 until count) {
      val style = items[points[3 * i].toInt()].style
      val bitmap = cache.get(style) ?: icons.drawBadge(style).also { cache.put(style, it) }
      canvas.drawBitmap(
          bitmap,
          points[3 * i + 1].toFloat() - bitmap.width / 2f,
          points[3 * i + 2].toFloat() - bitmap.height / 2f,
          null,
      )
    }
  }
}

// Rendering data must not retain an Android View or Context on the GL thread.
internal class MarkerIcons(
    private val items: Array<ChartMarkerOverlay.Item>,
    private val density: Float,
) {
  fun style(index: Int) = items[index].style

  private fun thumbnail(value: String): Bitmap? {
    if (value.isEmpty() || value.length > 98304) return null
    val bytes =
        try {
          Base64.decode(value, Base64.DEFAULT)
        } catch (_: IllegalArgumentException) {
          return null
        }
    val bounds = BitmapFactory.Options().apply { inJustDecodeBounds = true }
    BitmapFactory.decodeByteArray(bytes, 0, bytes.size, bounds)
    return if (bounds.outWidth in 1..128 && bounds.outHeight in 1..128)
        BitmapFactory.decodeByteArray(bytes, 0, bytes.size)
    else null
  }

  fun drawBadge(style: ChartMarkerOverlay.Badge): Bitmap {
    val bitmap =
        Bitmap.createBitmap(
            (style.width * density).roundToInt(),
            (style.height * density).roundToInt(),
            Bitmap.Config.ARGB_8888,
        )
    val canvas = Canvas(bitmap)
    val unit = style.scale * density
    canvas.scale(unit, unit)
    val total = style.label.toIntOrNull()
    if (style.avatars.isEmpty() || total == null) {
      canvas.circle(style, 11f, thumbnail(style.image), style.label)
      return bitmap
    }
    val gaps = style.avatars.size - if (total > style.avatars.size) 0 else 1
    val step = min(16f, (style.span - 22f) / max(1, gaps))
    var drawn = 0
    for (encoded in style.avatars) {
      val face = thumbnail(encoded) ?: continue
      canvas.circle(style, 11f + drawn * step, face, "")
      drawn++
    }
    val extra = total - drawn
    if (drawn == 0) {
      canvas.circle(style, style.span / 2f, null, style.label)
    } else if (extra > 0) {
      canvas.circle(style, style.span - 10f, null, if (extra > 99) "99+" else "+$extra", 10f)
    }
    return bitmap
  }

  private fun Canvas.circle(
      style: ChartMarkerOverlay.Badge,
      offset: Float,
      face: Bitmap?,
      label: String,
      r: Float = 11f,
  ) {
    val x = if (style.vertical) 11f else offset
    val y =
        when {
          !style.vertical -> 11f
          style.direction == "up" -> style.span - offset
          else -> offset
        }
    val paint = Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
    paint.color = style.border ?: Color.BLACK
    drawCircle(x, y, r, paint)
    paint.color = if (face == null) style.color else style.border ?: style.color
    drawCircle(x, y, r - 1, paint)
    if (face != null) {
      val edge = r - 2.5f
      save()
      clipPath(Path().apply { addCircle(x, y, edge, Path.Direction.CW) })
      drawBitmap(face, null, RectF(x - edge, y - edge, x + edge, y + edge), paint)
      restore()
    } else {
      paint.color = Color.WHITE
      paint.textAlign = Paint.Align.CENTER
      paint.typeface = Typeface.DEFAULT_BOLD
      paint.textSize = 11f
      paint.textSize *= min(1f, (2 * r - 4) / paint.measureText(label))
      drawText(label, x, y - (paint.ascent() + paint.descent()) / 2, paint)
    }
  }
}
