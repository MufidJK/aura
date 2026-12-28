import { text } from '@/text/text.ts'

/** A tap only puts the question in the input: the member can change it, and then sends it. */
export function Examples({ onPick }: { onPick: (question: string) => void }) {
  return (
    <ul className="flex flex-col gap-2">
      {Object.values(text.ask.examples).map((question) => (
        <li key={question}>
          <button
            type="button"
            onClick={() => onPick(question)}
            className="min-h-12 w-full rounded-control border-2 border-control px-3.5 py-2 text-left text-base underline-offset-4 hover:underline active:border-primary active:bg-primary active:text-on-primary"
          >
            {question}
          </button>
        </li>
      ))}
    </ul>
  )
}
