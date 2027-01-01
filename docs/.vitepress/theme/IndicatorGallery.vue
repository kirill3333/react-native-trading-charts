<script setup lang="ts">
import { withBase } from 'vitepress';
import ChartShot from './ChartShot.vue';
import Gallery from './Gallery.vue';

defineProps<{
  id: string;
  title: string;
  description: string;
  examples: {
    label: string;
    name: string;
    text: string;
    page: string;
    icon: string;
  }[];
}>();
</script>

<template>
  <Gallery
    :id="id"
    :examples="examples"
    class="study wrap"
    v-slot="{ current, select }"
  >
    <div class="study-copy">
      <h2>{{ title }}</h2>
      <p>{{ description }}</p>
      <div class="picker" role="group" :aria-label="title">
        <button
          v-for="item in examples"
          :key="item.name"
          type="button"
          :aria-pressed="item.name === current.name"
          @click="select(item.name)"
        >
          <svg
            aria-hidden="true"
            viewBox="0 0 24 24"
            fill="none"
            stroke="currentColor"
            stroke-width="1.8"
            stroke-linecap="round"
            stroke-linejoin="round"
          >
            <path :d="item.icon" /></svg
          >{{ item.label }}
        </button>
      </div>
      <div aria-live="polite">
        <p>{{ current.text }}</p>
        <a class="more" :href="withBase('/docs/' + current.page + '.html')">
          {{ current.label }} guide
          <svg aria-hidden="true"><use href="#tc-arrow" /></svg>
        </a>
      </div>
    </div>
    <div class="study-preview">
      <ChartShot
        :name="current.name"
        :alt="current.label + ' on the 15-minute XRP/USDT chart'"
      />
    </div>
  </Gallery>
</template>
