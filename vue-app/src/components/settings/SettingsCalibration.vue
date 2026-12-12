<template>
    <div class="flex-vst gap-one">
        <h2 class="medium hide-m flex-self-start">{{ $t('settings.calibration') }}</h2>

        <!-- Axis selection, only with elevation rotor -->
        <div v-if="settingsStore.hasElevation" class="axis-tabs flex-cl gap-half">
            <button
                v-for="item in axes"
                :key="item.axis"
                class="btn-std-resp bold"
                :class="{ 'axis-inactive': axis !== item.axis }"
                :disabled="axis === item.axis"
                @click="axis = item.axis"
            >
                {{ $t(item.label) }}
            </button>
        </div>

        <ADC :axis="activeAxis" :key="'adc-' + activeAxis"></ADC>
        <VoltageDivider :axis="activeAxis" :key="'div-' + activeAxis"></VoltageDivider>
        <CalibrationCurrent :axis="activeAxis" :key="'cur-' + activeAxis"></CalibrationCurrent>
        <Calibration :axis="activeAxis" :key="'cal-' + activeAxis"></Calibration>
    </div>
</template>

<script setup>
import CalibrationCurrent from '@/components/settings/CalibrationCurrent.vue';
import ADC from '@/components/settings/ADC.vue';
import VoltageDivider from '@/components/settings/VoltageDivider.vue';
import Calibration from '@/components/settings/Calibration.vue';

import { ref, computed } from 'vue';
import { useSettingsStore } from '@/stores/settings';
const settingsStore = useSettingsStore();

const axes = [
    { axis: 'az', label: 'commons.azimut' },
    { axis: 'el', label: 'commons.elevation' }
];

// Calibrated axis, always azimuth without elevation rotor
const axis = ref('az');
const activeAxis = computed(() => (settingsStore.hasElevation ? axis.value : 'az'));
</script>

<style lang="scss" scoped>
.axis-tabs {
    flex-wrap: wrap;

    button:disabled {
        cursor: default;
        filter: none;
    }
}

.axis-inactive {
    opacity: 0.55;
}
</style>
