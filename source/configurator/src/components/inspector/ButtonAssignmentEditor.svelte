<script lang="ts">
    import type { Snippet } from 'svelte';
    import { XIcon, CheckIcon } from '@lucide/svelte';
    import type { ButtonAssignment, PendingButtonAssignment, SequenceStep } from '@model/configurator-types.ts';
    import ButtonActionPanel from './ButtonActionPanel.svelte';

    interface Props {
        currentAssignment: ButtonAssignment | null;
        resetKey:          unknown;
        header?:           Snippet;
        onSave:            (pendingAssignment: PendingButtonAssignment | null) => void;
        onCancel:          () => void;
    }

    let { currentAssignment, resetKey, header, onSave, onCancel }: Props = $props();

    let pendingAssignment = $state<PendingButtonAssignment | null>(null);

    $effect(() => {
        resetKey; // reset pending state when key changes
        pendingAssignment = null;
    });
</script>

<div class="flex flex-col gap-4 flex-1 min-h-0">
    {@render header?.()}

    {#key resetKey}
        <ButtonActionPanel
            {currentAssignment}
            onAssignSingle={(step: SequenceStep) => { pendingAssignment = { kind: 'single_action', step }; }}
            onAssignSequence={(steps: SequenceStep[], name: string | undefined, delayMs: number) => { pendingAssignment = { kind: 'anonymous_sequence', steps, name, delayMs }; }}
            onAssignNamed={(sequenceId: number) => { pendingAssignment = { kind: 'named_sequence', sequenceId }; }}
        />
    {/key}

    <div class="flex justify-end items-center gap-2 shrink-0 pt-2 border-t border-surface-200-800 mt-auto">
        <button class="btn btn-sm preset-tonal" onclick={onCancel}><XIcon class="size-3.5" />Cancel</button>
        <button class="btn btn-sm preset-filled-primary-500" onclick={() => onSave(pendingAssignment)}><CheckIcon class="size-3.5" />Save</button>
    </div>
</div>
