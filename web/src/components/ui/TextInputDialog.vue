<template>
  <TransitionRoot :show="open" as="template">
    <Dialog @close="$emit('cancel')" class="relative z-50">
      <TransitionChild
        as="template"
        enter="duration-150 ease-out"
        enter-from="opacity-0"
        enter-to="opacity-100"
        leave="duration-100 ease-in"
        leave-from="opacity-100"
        leave-to="opacity-0"
      >
        <div class="fixed inset-0 bg-black/70 backdrop-blur-xs" aria-hidden="true" />
      </TransitionChild>

      <div class="fixed inset-0 flex items-center justify-center p-4">
        <TransitionChild
          as="template"
          enter="duration-150 ease-out"
          enter-from="opacity-0 scale-95"
          enter-to="opacity-100 scale-100"
          leave="duration-100 ease-in"
          leave-from="opacity-100 scale-100"
          leave-to="opacity-0 scale-95"
        >
          <DialogPanel class="w-full max-w-sm rounded-xl border border-slate-700 bg-slate-900 p-5 shadow-2xl">
            <DialogTitle class="text-base font-semibold text-slate-100">{{ title }}</DialogTitle>
            <DialogDescription v-if="description" class="mt-1 text-xs text-slate-400">
              {{ description }}
            </DialogDescription>
            <label :for="inputId" class="mt-3 block text-xs font-medium text-slate-400">
              {{ label }}
              <input
                :id="inputId"
                ref="inputEl"
                v-model="value"
                type="text"
                :maxlength="maxlength"
                :placeholder="placeholder"
                autocapitalize="characters"
                autocomplete="off"
                spellcheck="false"
                class="mt-1.5 w-full rounded-lg border border-slate-700 bg-slate-950 px-3 py-2 font-mono text-sm text-slate-100 uppercase focus:border-amber-500 focus:outline-none"
                @input="onInput"
                @keyup.enter="submit"
              />
            </label>
            <div class="mt-4 flex justify-end gap-2">
              <BaseButton size="sm" @click="$emit('cancel')">Cancel</BaseButton>
              <BaseButton variant="primary" size="sm" :disabled="!value.trim()" @click="submit">
                {{ confirmLabel }}
              </BaseButton>
            </div>
          </DialogPanel>
        </TransitionChild>
      </div>
    </Dialog>
  </TransitionRoot>
</template>

<script setup lang="ts">
import { nextTick, ref, useId, watch } from 'vue';
import { Dialog, DialogDescription, DialogPanel, DialogTitle, TransitionChild, TransitionRoot } from '@headlessui/vue';
import { normalizeDosInput } from '../../api';
import BaseButton from './BaseButton.vue';

const props = withDefaults(
  defineProps<{
    open: boolean;
    title: string;
    description?: string;
    label: string;
    placeholder?: string;
    initialValue?: string;
    maxlength?: number;
    confirmLabel?: string;
    dosMode?: 'none' | 'file' | 'folder';
  }>(),
  {
    initialValue: '',
    maxlength: 12,
    confirmLabel: 'Save',
    dosMode: 'none',
  },
);

const emit = defineEmits<{
  confirm: [value: string];
  cancel: [];
}>();

const inputId = useId();
const inputEl = ref<HTMLInputElement | null>(null);
const value = ref('');

watch(
  () => props.open,
  async (isOpen) => {
    if (isOpen) {
      value.value =
        props.dosMode === 'none'
          ? props.initialValue
          : normalizeDosInput(props.initialValue, props.dosMode === 'file');
      await nextTick();
      inputEl.value?.focus();
      inputEl.value?.select();
    }
  },
);

function onInput(event: Event) {
  if (props.dosMode === 'none') return;
  const target = event.target as HTMLInputElement;
  const normalized = normalizeDosInput(target.value, props.dosMode === 'file');
  value.value = normalized;
  if (target.value !== normalized) {
    target.value = normalized;
  }
}

function submit() {
  const trimmed = value.value.trim();
  const finalValue = props.dosMode === 'none' ? trimmed : trimmed.replace(/\.+$/, '');
  if (finalValue) {
    emit('confirm', finalValue);
  }
}
</script>
