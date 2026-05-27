<script lang="ts">
    import { dndzone } from 'svelte-dnd-action';
    import type { DndEvent } from 'svelte-dnd-action';
    import type { State, ScreenButton } from '@model/configurator-types.ts';
    import { configuratorStore } from '@stores/configurator-store.svelte.ts';
    import { resolveAssignmentDisplay } from '@utils/assignment-display.ts';
    import ButtonCard from './ButtonCard.svelte';

    interface Props {
        state:    State;
        onSelect: (button: ScreenButton) => void;
    }

    // Destructured as `stateData` to avoid naming conflict with the $state rune
    let { state: stateData, onSelect }: Props = $props();

    let orderedButtons = $state([...stateData.screenButtons]);

    $effect(() => {
        orderedButtons = [...stateData.screenButtons];
    });

    let nextButtonId = $derived(
        stateData.screenButtons.reduce((max, btn) => Math.max(max, btn.id), 0) + 1
    );

    function handleDndConsider(event: CustomEvent<DndEvent<ScreenButton>>) {
        orderedButtons = event.detail.items;
    }

    function handleDndFinalize(event: CustomEvent<DndEvent<ScreenButton>>) {
        orderedButtons = event.detail.items;
        configuratorStore.updateState({ ...stateData, screenButtons: orderedButtons });
    }

    function addButton() {
        const newButton: ScreenButton = { id: nextButtonId, label: 'New Button', assignment: null };
        configuratorStore.updateState({ ...stateData, screenButtons: [...stateData.screenButtons, newButton] });
    }

    function removeButton(button: ScreenButton) {
        const updatedState: State = { ...stateData, screenButtons: stateData.screenButtons.filter(b => b.id !== button.id) };
        configuratorStore.updateState(updatedState);
        if (button.assignment?.kind === 'sequence') {
            configuratorStore.deleteAnonymousSequence(button.assignment.sequenceId);
        }
    }
</script>

<div class="flex flex-col gap-2">
    {#if stateData.screenButtons.length === 0}
        <p class="text-sm text-surface-500-400 text-center m-0 py-4">No buttons yet. Add one below.</p>
    {:else}
        <!-- svelte-ignore a11y_no_static_element_interactions -->
        <div
            use:dndzone={{ items: orderedButtons, flipDurationMs: 200 }}
            onconsider={handleDndConsider}
            onfinalize={handleDndFinalize}
            class="flex flex-col gap-2"
        >
            {#each orderedButtons as btn (btn.id)}
                {@const display  = resolveAssignmentDisplay(btn.assignment, configuratorStore.sequences, configuratorStore.devices, configuratorStore.states)}
                {@const stepWord = display.steps.length === 1 ? 'step' : 'steps'}
                {@const subtitle = display.kind === 'named_sequence'
                    ? `${display.title} · ${display.steps.length} ${stepWord}`
                    : display.title}
                <ButtonCard
                    title={btn.label}
                    {subtitle}
                    kind={display.kind}
                    steps={display.steps}
                    showDragHandle={true}
                    onEdit={() => onSelect(btn)}
                    onClear={btn.assignment ? () => configuratorStore.removeScreenButtonAssignment(btn.id) : undefined}
                    onDelete={() => removeButton(btn)}
                />
            {/each}
        </div>
    {/if}

    <hr class="hr" />

    <!-- svelte-ignore a11y_click_events_have_key_events -->
    <!-- svelte-ignore a11y_no_static_element_interactions -->
    <button class="btn btn-sm hover:preset-tonal" onclick={addButton}>
        Add Button
    </button>
</div>
