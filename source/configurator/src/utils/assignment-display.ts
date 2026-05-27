import type { ButtonAssignment, Device, Sequence, SequenceStep, State } from '@model/configurator-types.ts';
import { SYSTEM_DEVICE_ID, SYSTEM_FN_NAVIGATE, SYSTEM_FN_PAUSE } from '@model/serialization.ts';

export type AssignmentKind = 'unassigned' | 'single_action' | 'anonymous_sequence' | 'named_sequence';

export interface AssignmentDisplay {
    kind:     AssignmentKind;
    title:    string;
    subtitle: string | null;
    steps:    SequenceStep[];
}

function resolveStepLabel(step: SequenceStep, states: State[]): string {
    if (step.kind === 'device') {
        return step.deviceFunction.name;
    }

    if (step.kind === 'navigate') {
        const state = states.find(s => s.id === step.targetStateId);
        return `Navigate → ${state?.name ?? 'Unknown'}`;
    }

    if (step.kind === 'pause') {
        return `Pause ${step.durationMs}ms`;
    }

    return 'Power off active';
}

function resolveStepAsDisplay(step: SequenceStep, states: State[]): AssignmentDisplay {
    if (step.kind === 'device') {
        return { kind: 'single_action', title: step.deviceFunction.name, subtitle: step.device.name, steps: [] };
    }

    if (step.kind === 'navigate') {
        const state = states.find(s => s.id === step.targetStateId);
        return { kind: 'single_action', title: `Navigate → ${state?.name ?? 'Unknown'}`, subtitle: 'System', steps: [] };
    }

    if (step.kind === 'pause') {
        return { kind: 'single_action', title: `Pause ${step.durationMs}ms`, subtitle: 'System', steps: [] };
    }

    return { kind: 'single_action', title: 'Power off active', subtitle: 'System', steps: [] };
}

export function resolveAssignmentDisplay(
    assignment: ButtonAssignment | null,
    sequences:  Sequence[],
    devices:    Device[],
    states:     State[]
): AssignmentDisplay {
    if (assignment === null) {
        return { kind: 'unassigned', title: 'Unassigned', subtitle: null, steps: [] };
    }

    if (assignment.kind === 'action') {
        if (assignment.deviceId === SYSTEM_DEVICE_ID) {
            if (assignment.functionId === SYSTEM_FN_NAVIGATE) {
                const state = states.find(s => s.id === assignment.data);
                return { kind: 'single_action', title: `Navigate → ${state?.name ?? 'Unknown'}`, subtitle: 'System', steps: [] };
            }

            if (assignment.functionId === SYSTEM_FN_PAUSE) {
                return { kind: 'single_action', title: `Pause ${assignment.data}ms`, subtitle: 'System', steps: [] };
            }

            return { kind: 'single_action', title: 'Power off active', subtitle: 'System', steps: [] };
        }

        const device         = devices.find(d => d.id === assignment.deviceId);
        const deviceFunction = device?.functions.find(f => f.id === assignment.functionId);

        return {
            kind:     'single_action',
            title:    deviceFunction?.name ?? 'Unknown function',
            subtitle: device?.name ?? 'Unknown device',
            steps:    [],
        };
    }

    const sequence = sequences.find(s => s.id === assignment.sequenceId);

    if (!sequence) {
        return { kind: 'anonymous_sequence', title: 'Unknown sequence', subtitle: null, steps: [] };
    }

    if (sequence.name === undefined && sequence.steps.length === 1) {
        return resolveStepAsDisplay(sequence.steps[0], states);
    }

    const stepCount       = sequence.steps.length;
    const additionalCount = stepCount - 1;
    const firstLabel      = stepCount > 0 ? resolveStepLabel(sequence.steps[0], states) : '';
    const subtitle        = additionalCount > 0 ? `${firstLabel} · +${additionalCount} more` : firstLabel;

    if (sequence.name !== undefined) {
        return { kind: 'named_sequence', title: sequence.name, subtitle, steps: sequence.steps };
    }

    return { kind: 'anonymous_sequence', title: `${stepCount}-step sequence`, subtitle, steps: sequence.steps };
}
