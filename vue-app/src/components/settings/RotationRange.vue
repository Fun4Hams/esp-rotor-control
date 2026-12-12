<template>
  <SettingCard :title="axisTitle('settings.rotationRange.title')">
    <template #icon>
      <Icon icon="fa-solid fa-rotate-right"></Icon>
    </template>

    <template #content>
      <p class="txt-dark">
        {{ $t(props.axis === 'el' ? 'settings.rotationRange.elDscr' : 'settings.rotationRange.dscr') }}
      </p>

      <div class="range-inputs border-box">
        <label for="min-angle" class="small txt-dark">
          {{
            $t('settings.rotationRange.minLabel', {
              min: limits.minMin,
              max: limits.minMax
            })
          }}
        </label>
        <label for="max-angle" class="small txt-dark">
          {{
            $t('settings.rotationRange.maxLabel', {
              min: limits.maxMin,
              max: limits.maxMax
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
          :min="limits.minMin"
          :max="limits.minMax"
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
          :min="limits.maxMin"
          :max="limits.maxMax"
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
import { useI18n } from 'vue-i18n';
import { useSettingsStore } from '@/stores/settings';
const settingsStore = useSettingsStore();

const props = defineProps({
  axis: { type: String, default: 'az' }   // 'az' or 'el'
});

// Title names the axis once there is an elevation rotor
const { t } = useI18n();
function axisTitle(key) {
  if (!settingsStore.hasElevation) {
    return t(key);
  }
  return t(key) + ' (' + t(props.axis === 'el' ? 'commons.elevation' : 'commons.azimut') + ')';
}

const limits = computed(() => settingsStore.angleLimits(props.axis));
const storedMin = computed(() => settingsStore.axisSetting(props.axis, 'minAngle'));
const storedMax = computed(() => settingsStore.axisSetting(props.axis, 'maxAngle'));

const newMin = ref(storedMin.value);
const newMax = ref(storedMax.value);
const isNewMinValid = computed(() => settingsStore.isValidMinAngle(newMin.value, props.axis));
const isNewMaxValid = computed(() => settingsStore.isValidMaxAngle(newMax.value, props.axis));
const hasChanged = computed(
  () => newMin.value !== storedMin.value || newMax.value !== storedMax.value
);

function apply() {
  settingsStore.setRotationRange(newMin.value, newMax.value, props.axis);
}

// Follow the range set on the controller
watch(
  () => [storedMin.value, storedMax.value],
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
