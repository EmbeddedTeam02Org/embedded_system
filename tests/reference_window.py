"""Reference from 58de085, used only in differential tests."""
from collections import deque
import os

class Window:
    def __init__(self):
        self.width=int(os.environ["WINDOW_MS"])
        self.minimum=int(os.environ["MIN_VALID_MS"])
        self.gap=int(os.environ["FRESH_MS"])
        self.warn=int(os.environ["WARN_PERCENT"])
        self.danger=int(os.environ["DANGER_PERCENT"])
        self.prev=None
        self.intervals=deque()
    def update(self,stamp,closed):
        if self.prev:
            last,state=self.prev
            if stamp<=last:
                raise ValueError("non-increasing frame timestamp")
            if state is not None and closed is not None and stamp-last<=self.gap:
                self.intervals.append((last,stamp,state))
        self.prev=stamp,closed
        start=stamp-self.width
        while self.intervals and self.intervals[0][1]<=start:
            self.intervals.popleft()
        valid=shut=0
        for a,b,s in self.intervals:
            dt=b-max(start,a)
            valid+=dt
            if s: shut+=dt
        if closed is None: level=-2
        elif valid<self.minimum: level=-1
        elif shut*100>=valid*self.danger: level=2
        elif shut*100>=valid*self.warn: level=1
        else: level=0
        return level,valid,shut
