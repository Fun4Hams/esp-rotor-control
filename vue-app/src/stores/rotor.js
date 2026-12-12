import { computed, reactive, watch } from 'vue';
import { defineStore } from 'pinia';

export const useRotorStore = defineStore('rotor', () => {
    // Cardinal directions
    const cardinals = [
        'N',
        'NNE',
        'NE',
        'ENE',
        'E',
        'ESE',
        'SE',
        'SSE',
        'S',
        'SSW',
        'SW',
        'WSW',
        'W',
        'WNW',
        'NW',
        'NNW'
    ];

    // **********************
    //    State, Reactives
    // **********************

    const rotor = reactive({
        rotation: 0, // -1: CCW, 0:Stop, 1:CW
        angle: 0.0,
        adc_v: 0.0,
        speed: 0, // 0-100
        target: null
    });

    // Optional elevation rotor, same keys. rotation: -1: DOWN, 0: Stop, 1: UP
    const elRotor = reactive({
        rotation: 0,
        angle: 0.0,
        adc_v: 0.0,
        speed: 0,
        target: null
    });

    // Rotor state of an axis ('az' or 'el')
    function rotorOf(axis) {
        return axis === 'el' ? elRotor : rotor;
    }

    // *************
    //    Getters
    // *************

    // Get cardinal direction
    const cardinal = computed(() => {
        // Convert any angle to compass range from 0° to 360°
        let cmp_angle = rotor.angle % 360
        if (cmp_angle < 0) {
            cmp_angle += 360;
        }
        // Get cardinal index
        const ci = Math.round(cmp_angle / (360 / cardinals.length));
        return cardinals[ci % cardinals.length];
    });

    // Get angle as string with zero decimals
    const angle = computed(() => {
        return rotor.angle.toFixed(0);
    });

    // Get angle as string with one decimal
    const angle1D = computed(() => {
        return rotor.angle.toFixed(1);
    });

    // Get elevation as string with one decimal
    const elAngle1D = computed(() => {
        return elRotor.angle.toFixed(1);
    });

    // Get wether rotor is in overlap mode
    const isOverlap = computed(() => {
        return rotor.angle > 360 || rotor.angle < 0;
    });

    // Get wether a target has been set
    const hasTarget = computed(() => {
        if (rotor.target == null) {
            return false;
        } else {
            return true;
        }
    });

    // Get speed JSON message
    const getSpeedMsg = computed(() => {
        return JSON.stringify({ speed: rotor.speed });
    });

    // Get elevation speed JSON message
    const getElSpeedMsg = computed(() => {
        return JSON.stringify({ speed: elRotor.speed });
    });

    // Get rotation JSON message
    function getRotationMsg(dir) {
        return JSON.stringify({ rotation: dir });
    }

    // Get auto-rotation request JSON message
    function getTargetMessage(angle, useOverlap, useSmoothSpeed) {
        return JSON.stringify({
            target: angle,
            useOverlap: useOverlap,
            useSmoothSpeed: useSmoothSpeed
        });
    }

    // *************
    //    Actions
    // *************

    // Reset target when rotor rotation stops
    watch(
        () => rotor.rotation,
        (newRotation, oldRotation) => {
            if (!newRotation && oldRotation) {
                rotor.target = null;
            }
        }
    );

    // Reset elevation target when elevation rotation stops
    watch(
        () => elRotor.rotation,
        (newRotation, oldRotation) => {
            if (!newRotation && oldRotation) {
                elRotor.target = null;
            }
        }
    );

    // *****
    return {
        rotor,
        elRotor,
        rotorOf,
        elAngle1D,
        getElSpeedMsg,
        cardinal,
        angle,
        angle1D,
        isOverlap,
        hasTarget,
        getRotationMsg,
        getSpeedMsg,
        getTargetMessage
    };
});
