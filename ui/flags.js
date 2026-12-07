// Simple SVG flags for the language picker.
const stripesH = (colors) =>
  `<svg viewBox="0 0 3 2" preserveAspectRatio="none">${colors
    .map((c, i) => `<rect y="${(2 / colors.length) * i}" width="3" height="${2 / colors.length}" fill="${c}"/>`)
    .join('')}</svg>`;

export const FLAGS = {
  uk:
    '<svg viewBox="0 0 60 30"><clipPath id="uk-clip"><path d="M30,15 h30 v15 z v15 h-30 z h-30 v-15 z v-15 h30 z"/></clipPath>' +
    '<rect width="60" height="30" fill="#012169"/><path d="M0,0 L60,30 M60,0 L0,30" stroke="#fff" stroke-width="6"/>' +
    '<path d="M0,0 L60,30 M60,0 L0,30" clip-path="url(#uk-clip)" stroke="#c8102e" stroke-width="4"/>' +
    '<path d="M30,0 v30 M0,15 h60" stroke="#fff" stroke-width="10"/><path d="M30,0 v30 M0,15 h60" stroke="#c8102e" stroke-width="6"/></svg>',
  russia: stripesH(['#ffffff', '#0039a6', '#d52b1e']),
};
