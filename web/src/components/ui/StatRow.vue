<template>
  <div class="row">
    <span>{{ label }}</span>
    <span aria-hidden="true" class="row-dots" />
    <span class="row-val">{{ value }}</span>
  </div>
</template>

<script setup lang="ts">
defineProps<{
  label: string;
  value: string;
}>();
</script>
