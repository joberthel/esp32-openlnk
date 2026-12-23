<template>
  <section class="win" :class="`win-${tone}`" :aria-label="title">
    <h2 v-if="title" class="ttl">{{ title }}</h2>
    <div v-if="$slots.headerAction" class="flex flex-wrap items-center justify-end gap-x-4 gap-y-2">
      <slot name="headerAction" />
    </div>
    <slot />
  </section>
</template>

<script setup lang="ts">
withDefaults(
  defineProps<{
    title?: string;
    tone?: 'grey' | 'blue' | 'black';
  }>(),
  { tone: 'grey' },
);
</script>
