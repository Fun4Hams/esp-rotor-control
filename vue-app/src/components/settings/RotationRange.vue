<template>
  <SettingCard :title="$t('settings.rotationRange.title')">
    <template #icon>
      <Icon icon="fa-solid fa-rotate-right"></Icon>
    </template>

    <template #content>
      <p class="txt-dark">
        {{ $t('settings.rotationRange.dscr') }}
      </p>

      <div class="range-inputs border-box">
        <label for="min-angle" class="small txt-dark">
          {{
            $t('settings.rotationRange.minLabel', {
              min: settingsStore.minAngleMin,
              max: settingsStore.minAngleMax
            })
          }}
        </label>
        <label for="max-angle" class="small txt-dark">
          {{
            $t('settings.rotationRange.maxLabel', {
              min: settingsStore.maxAngleMin,
              max: settingsStore.maxAngleMax
            })
          }}
        </label>
        <span></span>

        <input
          v-model.number="newMin"
          id="min-angle"
          class="input-std-resp"
          :class="{ 'red-outline': !isNewMinValid }"
          type="number"
          step="1"
          :min="settingsStore.minAngleMin"
          :max="settingsStore.minAngleMax"
          :disabled="settingsStore.isLockedByElse"
          @keyup.enter="apply()"
        />
        <input
          v-model.number="newMax"
          id="max-angle"
          class="input-std-resp"
          :class="{ 'red-outline': !isNewMaxValid }"
          type="number"
          step="1"
          :min="settingsStore.maxAngleMin"
          :max="settingsStore.maxAngleMax"
          :disabled="settingsStore.isLockedByElse"
          @keyup.enter="apply()"
        />
        <button
          class="btn-std-resp bold"
          :title="$t('settings.rotationRange.btnDscr')"
          :disabled="settingsStore.isLockedByElse || !isNewMinValid || !isNewMaxValid || !hasChanged"
          @click="apply()"
        >
          <Icon icon="fa-solid fa-check"></Icon>&nbsp;{{ $t('commons.accept') }}
        </button>
      </div>
    </template>
  </SettingCard>
</template>

<script setup>
import SettingCard from '@/components/settings/SettingCard.vue';
import { ref, computed, watch } from 'vue';
import { useSettingsStore } from '@/stores/settings';
const settingsStore = useSettingsStore();

const newMin = ref(settingsStore.settings.minAngle);
const newMax = ref(settingsStore.settings.maxAngle);
const isNewMinValid = computed(() => settingsStore.isValidMinAngle(newMin.value));
const isNewMaxValid = computed(() => settingsStore.isValidMaxAngle(newMax.value));
const hasChanged = computed(
  () =>
    newMin.value !== settingsStore.settings.minAngle ||
    newMax.value !== settingsStore.settings.maxAngle
);

function apply() {
  settingsStore.setRotationRange(newMin.value, newMax.value);
}

// Follow the range set on the controller
watch(
  () => [settingsStore.settings.minAngle, settingsStore.settings.maxAngle],
  ([min, max]) => {
    newMin.value = min;
    newMax.value = max;
  }
);
</script>

<style lang="scss" scoped>
.range-inputs {
  display: grid;
  grid-template-columns: 1fr 1fr auto;
  gap: 0.5em;
  align-items: end;
}
</style>
