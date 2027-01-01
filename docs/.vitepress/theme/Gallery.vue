<script setup lang="ts" generic="T extends { name: string }">
import { computed, onMounted, onUnmounted, ref } from 'vue';

const props = defineProps<{ id: string; examples: T[] }>();
const selection = ref('');
const current = computed(
  () =>
    props.examples.find((item) => item.name === selection.value) ??
    props.examples[0]!
);

// Restore shared examples after hydration, keeping the section anchor for scrolling.
function readSelection() {
  selection.value =
    new URLSearchParams(window.location.search).get(props.id) ?? '';
}
function select(name: string) {
  selection.value = name;
  const url = new URL(window.location.href);
  if (name === props.examples[0]?.name) url.searchParams.delete(props.id);
  else url.searchParams.set(props.id, name);
  url.hash = props.id;
  window.history.replaceState(window.history.state, '', url);
}
onMounted(() => {
  readSelection();
  window.addEventListener('popstate', readSelection);
});
onUnmounted(() => window.removeEventListener('popstate', readSelection));
</script>

<template>
  <section :id="id">
    <slot :current="current" :select="select" />
  </section>
</template>
