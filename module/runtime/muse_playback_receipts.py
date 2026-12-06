"""Bounded, text-free terminal receipts for a single controller boot session."""
from collections import OrderedDict

class PlaybackReceipts:
    def __init__(self):
        self.results = OrderedDict()

    def clear(self):
        self.results.clear()

    def finish(self, generation, result):
        if type(generation) is not int or generation <= 0 or result not in ('done', 'cancelled', 'error'):
            raise ValueError('Invalid playback receipt')
        self.results[generation] = result
        while len(self.results) > 16:
            self.results.popitem(last=False)

    def fields(self, generation):
        result = self.results.get(generation)
        return dict(playback_result=result, playback_result_generation=generation if result else 0,
                    playback_result_joined=bool(result))
