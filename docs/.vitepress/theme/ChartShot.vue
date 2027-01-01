<script setup lang="ts">
import { computed, onMounted, onUnmounted, ref, watchEffect } from 'vue';
import { withBase } from 'vitepress';

const props = defineProps<{
  name: string;
  alt: string;
  // Top of the plot in the 402 × 874 pt settings screenshots.
  chartTop?: number;
  priority?: boolean;
  video?: string;
  emoji?: boolean;
}>();
const src = computed(() => withBase('/assets/' + props.name + '.webp'));
const viewer = ref<HTMLDialogElement>();
const fullScreen = ref(false);
const showPlot = computed(
  () => props.chartTop !== undefined && !fullScreen.value
);
const zoomed = ref(false);
const expanded = ref(false);
const visible = ref(false);
const paused = ref(true);
const failed = ref(false);
const videoSrc = computed(() =>
  props.video && !failed.value
    ? withBase('/assets/showcase/' + props.video + '.mp4')
    : undefined
);
const preview = ref<HTMLButtonElement>();
const player = ref<HTMLVideoElement>();
const largePlayer = ref<HTMLVideoElement>();
let observer: IntersectionObserver | undefined;
let motion: MediaQueryList | undefined;
function followMotionSetting() {
  paused.value = !!motion?.matches;
}
onMounted(() => {
  motion = window.matchMedia('(prefers-reduced-motion: reduce)');
  followMotionSetting();
  motion.addEventListener('change', followMotionSetting);
  observer = new IntersectionObserver(([entry]) => {
    visible.value = !!entry?.isIntersecting;
  });
  observer.observe(preview.value!);
});
onUnmounted(() => {
  observer?.disconnect();
  motion?.removeEventListener('change', followMotionSetting);
});
watchEffect(() => {
  const inline = visible.value ? player.value : undefined;
  const active = expanded.value ? largePlayer.value : inline;
  for (const video of [player.value, largePlayer.value]) {
    if (!video) continue;
    if (video === active && !paused.value) {
      video.play().catch((error) => {
        if (error.name === 'NotAllowedError') paused.value = true;
      });
    } else video.pause();
  }
});
function openViewer() {
  expanded.value = true;
  viewer.value?.showModal();
}
const offset = computed(() =>
  props.chartTop === undefined ? undefined : (-props.chartTop / 221) * 100 + '%'
);
</script>

<template>
  <div class="preview" :class="chartTop === undefined ? 'device' : 'plot'">
    <button
      ref="preview"
      type="button"
      class="shot"
      :class="chartTop === undefined ? 'phone' : 'detail'"
      :aria-label="'Enlarge screenshot: ' + alt"
      aria-haspopup="dialog"
      @click="openViewer"
    >
      <span class="frame">
        <span
          v-if="chartTop === undefined"
          class="side-keys"
          aria-hidden="true"
        ></span>
        <span class="screen">
          <Transition name="reveal">
            <img
              :key="name + !!emoji"
              :src="src"
              :style="{ top: offset }"
              width="1206"
              height="2622"
              decoding="async"
              :fetchpriority="priority ? 'high' : 'low'"
              :alt="alt"
            />
          </Transition>
          <video
            v-if="videoSrc"
            ref="player"
            muted
            loop
            playsinline
            preload="none"
            @error="failed = true"
            :poster="src"
            :src="videoSrc"
            :style="{ top: offset }"
            aria-hidden="true"
          />
          <span v-if="emoji" class="emoji" aria-hidden="true"
            ><span>🔔</span><span>🚀</span></span
          >
        </span>
      </span>
    </button>
    <button
      v-if="videoSrc"
      type="button"
      class="playback"
      :aria-label="paused ? 'Play chart recording' : 'Pause chart recording'"
      @click="paused = !paused"
    >
      <svg viewBox="0 0 24 24" aria-hidden="true" fill="currentColor">
        <path :d="paused ? 'M6 3L21 12 6 21Z' : 'M5 4h5v16H5zM14 4h5v16h-5z'" />
      </svg>
    </button>
  </div>
  <dialog
    ref="viewer"
    :aria-label="alt"
    @click.self="viewer?.close()"
    @close="
      expanded = false;
      fullScreen = false;
      zoomed = false;
    "
  >
    <template v-if="expanded">
      <div
        :class="[showPlot ? 'plot-scroll' : 'portrait-scroll', { zoomed }]"
        tabindex="0"
        role="region"
        :aria-label="showPlot ? 'Enlarged chart' : 'Full screenshot'"
      >
        <div :class="showPlot ? 'detail' : 'portrait'">
          <video
            v-if="videoSrc"
            ref="largePlayer"
            muted
            loop
            playsinline
            @error="failed = true"
            :poster="src"
            :src="videoSrc"
            :style="{ top: offset }"
            :aria-label="alt"
          />
          <img v-else :src="src" :alt="alt" :style="{ top: offset }" />
          <span v-if="emoji" class="emoji" aria-hidden="true"
            ><span>🔔</span><span>🚀</span></span
          >
        </div>
      </div>
      <div class="viewer-actions">
        <small v-if="zoomed">Scroll to explore the chart</small>
        <button type="button" @click="zoomed = !zoomed">
          {{ zoomed ? 'Fit chart' : 'Zoom in' }}
        </button>
        <button v-if="videoSrc" type="button" @click="paused = !paused">
          {{ paused ? 'Play' : 'Pause' }}
        </button>
        <button
          v-if="chartTop !== undefined && !emoji"
          type="button"
          @click="
            fullScreen = !fullScreen;
            zoomed = false;
          "
        >
          {{ fullScreen ? 'Chart detail' : 'Full screenshot' }}
        </button>
      </div>
    </template>
    <button
      class="close"
      type="button"
      aria-label="Close screenshot"
      autofocus
      @click="viewer?.close()"
    >
      <svg
        aria-hidden="true"
        viewBox="0 0 24 24"
        fill="none"
        stroke="currentColor"
        stroke-width="2"
      >
        <path d="m6 6 12 12M6 18 18 6" />
      </svg>
    </button>
  </dialog>
</template>

<style scoped>
.preview {
  position: relative;
  width: 100%;
  min-width: 0;
}
.device {
  aspect-ratio: 430 / 902;
  border-radius: 16.3% / 7.76%;
}
.device .shot {
  height: 100%;
  aspect-ratio: auto;
}
.playback {
  top: 10px;
  right: 10px;
  position: absolute;
  display: grid;
  place-items: center;
  width: 44px;
  height: 44px;
  border-radius: 50%;
  background: #16191a;
  color: var(--ink);
  border: 1px solid #353a3c;
}
.device .playback {
  right: -28px;
  top: -10px;
  background: transparent;
  border: none;
}
.device .playback::before {
  position: absolute;
  content: '';
  inset: 5px;
  background: #121616;
  border: 1px solid #34393a;
  border-radius: 50%;
}
.playback svg {
  position: relative;
}
@media (max-width: 760px) {
  .device .playback {
    right: -24px;
  }
}
.device .playback svg {
  width: 16px;
  height: 16px;
}
.playback:hover {
  color: var(--accent);
}
.emoji {
  position: absolute;
  inset: 0;
  container-type: inline-size;
}
.emoji span {
  position: absolute;
  display: grid;
  place-items: center;
  width: 8%;
  aspect-ratio: 1;
  background: #272b30;
  border-radius: 50%;
  font-size: 5cqw;
  line-height: 1;
}
.emoji span:first-child {
  left: 14%;
  top: 73%;
}
.emoji span:last-child {
  left: 42%;
  top: 9%;
}

.shot {
  display: block;
  position: relative;
  cursor: zoom-in;
  width: 100%;
}
.frame,
.screen {
  display: contents;
}
/* 402 × 874 pt display with a 14 pt rim and bezel on each side. */
.phone .frame {
  aspect-ratio: 430 / 902;
  border-radius: 16.3% / 7.76%;

  display: block;
  position: absolute;
  inset: 0 0 auto;
  background: linear-gradient(
    118deg,
    #54595c 2%,
    #d7dbdc 9%,
    #555b60 18%,
    #272b30 34%,
    #92999e 49%,
    #40454a 68%,
    #b3b8ba 87%,
    #353a40 98%
  );
  box-shadow: inset 0 0 0 1px #16191b;
}
.phone {
  border-radius: inherit;
  isolation: isolate;
}
.phone .frame::before {
  content: '';
  position: absolute;
  inset: 0.5% 1.05%;
  border-radius: 15.6% / 7.34%;
  background: #020203;
}
.phone .screen {
  display: block;
  position: absolute;
  inset: 1.55% 3.26%;
  border-radius: 14% / 6.42%;
  overflow: hidden;
  background: #0c0c0e;
}
.phone .screen::before,
.phone .screen::after {
  content: '';
  position: absolute;
  z-index: 1;
  border-radius: 999px;
}
.phone .screen::before {
  inset: 1.35% 35% auto;
  aspect-ratio: 120 / 36;
  background: radial-gradient(
    circle at 85% 50%,
    #1d283c,
    #080912 4%,
    #101217 5%,
    #000 6%
  );
}
.phone .screen::after {
  inset: auto 33% 0.95%;
  height: 0.56%;
  background: #f5f5f5;
}
.side-keys,
.side-keys::before,
.side-keys::after,
.phone .frame::after {
  content: '';
  position: absolute;
  border-radius: 2px;
  background: linear-gradient(#989da1, #44494f 9%, #62686d 91%, #24272a);
}
.side-keys {
  left: -0.7%;
  width: 0.92%;
  top: 18%;
  height: 3.8%;
}
.side-keys::before,
.side-keys::after {
  left: 0;
  width: 100%;
  height: 185%;
  top: 175%;
}
.side-keys::after {
  top: 410%;
}
.phone .frame::after {
  right: -0.7%;
  width: 0.92%;
  top: 29%;
  height: 11%;
}
.shot video,
.plot-scroll video,
.shot img,
.plot-scroll img {
  display: block;
  width: 100%;
  height: auto;
}
.detail {
  /* The chart area of each settings screenshot is 221 pt tall. */
  position: relative;
  overflow: hidden;
  aspect-ratio: 402 / 221;
  border-radius: 16px;
  background: #0c0c0e;
  outline: 1px solid var(--edge);
}
.detail:hover {
  outline-color: #7d998f;
}
.phone video {
  position: absolute;
  inset: 0;
}
.detail img,
.detail video {
  position: absolute;
  left: 0;
}
dialog {
  margin: auto;
  padding: 0;
  border: 0;
  background: transparent;
  max-height: none;
  max-width: none;
}
:global(html:has(.tc dialog[open])) {
  overflow: hidden;
}
dialog::backdrop {
  background: rgb(0 0 0 / 92%);
}
.portrait-scroll {
  border-radius: 12% / 5.5%;
  outline: 1px solid var(--edge);
}
.portrait-scroll.zoomed {
  border-radius: 12px;
}
.portrait img,
.portrait video {
  width: 100%;
  height: auto;
  display: block;
}
.portrait {
  display: block;
  max-width: none;
  width: min(94vw, calc((100dvh - 172px) * 402 / 874));
}
.portrait-scroll.zoomed .portrait {
  width: min(188vw, calc((100dvh - 172px) * 804 / 874));
}
.portrait-scroll,
.plot-scroll {
  max-width: 94vw;
  max-height: calc(100dvh - 172px);
  overscroll-behavior: contain;
  overflow: auto;
  scrollbar-color: #48625c var(--base);
}
.plot-scroll {
  border-radius: 16px;
}
.plot-scroll .detail {
  width: min(1206px, 94vw, calc((100dvh - 172px) * 402 / 221));
}
.zoomed .detail {
  width: min(2412px, 188vw, calc((100dvh - 172px) * 804 / 221));
}
.viewer-actions {
  position: fixed;
  bottom: max(16px, env(safe-area-inset-bottom));
  left: 0;
  width: 100%;
  display: flex;
  justify-content: center;
  gap: 6px;
  flex-wrap: wrap;
}
.viewer-actions small {
  width: 100%;
  text-align: center;
  font-size: 14px;
}
.viewer-actions button {
  background: #192125;
  border-radius: 9px;
  padding: 12px;
  color: var(--ink);
  font-size: 14px;
  min-height: 44px;
}
.viewer-actions button:hover {
  background: #263338;
}
.close {
  position: fixed;
  top: 16px;
  right: 16px;
  padding: 12px;
  border-radius: 50%;
  background: white;
  color: #111;
}
@media (max-width: 400px) {
  .viewer-actions button {
    padding: 8px;
    font-size: 13px;
  }
}
@media (prefers-reduced-motion: no-preference) {
  .reveal-enter-active {
    animation: reveal-plot 0.35s cubic-bezier(0.2, 0.8, 0.15, 1);
  }
  @keyframes reveal-plot {
    from {
      clip-path: inset(0 100% 0 0);
    }
    to {
      clip-path: inset(0);
    }
  }
}
</style>
