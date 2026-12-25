import { COLORS, VISITED_COLORS } from "./GridCanvas";

const visitedGradient = `linear-gradient(90deg, ${VISITED_COLORS[0]}, ${VISITED_COLORS[VISITED_COLORS.length - 1]})`;

const ITEMS: { label: string; swatch: string; round?: boolean }[] = [
  { label: "Start", swatch: COLORS.start, round: true },
  { label: "End", swatch: COLORS.end, round: true },
  { label: "Wall", swatch: COLORS.wall },
  { label: "Visited (early → late)", swatch: visitedGradient },
  { label: "Path", swatch: COLORS.path },
];

/** Key for the cell colours used by every grid canvas. */
export function Legend({ className = "" }: { className?: string }) {
  return (
    <ul className={`legend ${className}`} aria-label="Legend">
      {ITEMS.map((item) => (
        <li key={item.label}>
          <span
            className={`swatch ${item.round ? "round" : ""} ${item.label === "Visited (early → late)" ? "wide" : ""}`}
            style={{ background: item.swatch }}
            aria-hidden="true"
          />
          {item.label}
        </li>
      ))}
    </ul>
  );
}
