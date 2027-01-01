<script setup lang="ts">
import { withBase } from 'vitepress';
import ChartShot from './ChartShot.vue';
import Gallery from './Gallery.vue';

defineProps<{
  id: string;
  title: string;
  guide: string;
  examples: {
    name: string;
    label: string;
    image: string;
    top: number;
    text: string;
    alt: string;
    page?: string;
    video?: string;
  }[];
}>();
</script>
<template>
  <Gallery
    :id="id"
    :examples="examples"
    class="tool"
    v-slot="{ current, select }"
  >
    <div class="tool-copy">
      <h3 v-if="id !== 'drawings'">{{ title }}</h3>
      <h2 v-else>{{ title }}</h2>
      <slot />
      <div class="choices" role="group" :aria-label="title">
        <button
          v-for="item of examples"
          :key="item.name"
          type="button"
          :aria-pressed="item.name === current.name"
          @click="select(item.name)"
        >
          {{ item.label }}
        </button>
      </div>
    </div>
    <ChartShot
      :name="'showcase/' + current.image"
      :chart-top="current.top"
      :alt="current.alt"
      :video="current.video"
      :emoji="current.name === 'emoji'"
    />
    <div class="tool-caption" aria-live="polite">
      <p>{{ current.text }}</p>
      <a
        class="more"
        :href="withBase('/docs/' + (current.page ?? guide) + '.html')"
        >{{ current.label }} guide
        <svg aria-hidden="true"><use href="#tc-arrow" /></svg
      ></a>
    </div>
  </Gallery>
</template>
