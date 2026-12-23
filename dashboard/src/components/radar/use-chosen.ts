import { useEffect, useRef, useState, type PointerEvent as ReactPointerEvent, type RefObject } from 'react'

/** A finger is never quite still. More than this is a swipe and not a tap. */
const TAP_PX = 10

interface Press {
  id: number
  x: number
  y: number
}

type Pointer = Pick<PointerEvent, 'pointerId' | 'clientX' | 'clientY'>

const pressOf = ({ pointerId, clientX, clientY }: Pointer): Press => ({ id: pointerId, x: clientX, y: clientY })

const isTap = (press: Press | null, { pointerId, clientX, clientY }: Pointer) =>
  press?.id === pointerId && Math.hypot(clientX - press.x, clientY - press.y) <= TAP_PX

/**
 * The value that somebody points at. A mouse chooses until it leaves the chart. A finger chooses
 * with a tap, and that stays until a tap somewhere else. `pick` gets the place in the chart.
 */
export function useChosen(chart: RefObject<SVGSVGElement | null>, pick: (x: number) => number | null) {
  const [chosen, setChosen] = useState<{ value: number; byTouch: boolean } | null>(null)
  const press = useRef<Press | null>(null)
  const stays = chosen?.byTouch === true

  useEffect(() => {
    if (!stays) return
    let outside: Press | null = null
    const isOutside = (event: PointerEvent) => !chart.current?.contains(event.target as Node)
    const down = (event: PointerEvent) => {
      outside = isOutside(event) ? pressOf(event) : null
    }
    const up = (event: PointerEvent) => {
      if (isTap(outside, event)) setChosen(null)
      outside = null
    }
    // Scrolling the page is not a tap, so the value stays.
    const cancel = () => {
      outside = null
    }
    document.addEventListener('pointerdown', down)
    document.addEventListener('pointerup', up)
    document.addEventListener('pointercancel', cancel)
    return () => {
      document.removeEventListener('pointerdown', down)
      document.removeEventListener('pointerup', up)
      document.removeEventListener('pointercancel', cancel)
    }
  }, [stays, chart])

  const choose = (event: ReactPointerEvent<SVGSVGElement>) => {
    const value = pick(event.clientX - event.currentTarget.getBoundingClientRect().left)
    const byTouch = event.pointerType === 'touch'
    setChosen((before) => {
      if (value === null) return null
      // The same object, so that a mouse that moves within one zone draws nothing.
      return before?.value === value && before.byTouch === byTouch ? before : { value, byTouch }
    })
  }

  return {
    chosen: chosen?.value ?? null,
    clear: () => setChosen(null),
    handlers: {
      onPointerDown: (event: ReactPointerEvent<SVGSVGElement>) => {
        if (event.pointerType === 'touch') press.current = pressOf(event)
        else choose(event)
      },
      onPointerMove: (event: ReactPointerEvent<SVGSVGElement>) => {
        if (event.pointerType !== 'touch') choose(event)
      },
      onPointerUp: (event: ReactPointerEvent<SVGSVGElement>) => {
        if (event.pointerType !== 'touch') return
        if (isTap(press.current, event)) choose(event)
        press.current = null
      },
      // The browser took the finger for scrolling.
      onPointerCancel: () => {
        press.current = null
      },
      // A finger also "leaves" when it is lifted, and that must not remove what it chose.
      onPointerLeave: (event: ReactPointerEvent<SVGSVGElement>) => {
        if (event.pointerType !== 'touch') setChosen((before) => (before?.byTouch ? before : null))
      },
    },
  }
}
