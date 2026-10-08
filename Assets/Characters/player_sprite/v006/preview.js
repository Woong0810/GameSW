'use strict';

const data = window.PLAYER_SPRITE;
const status = document.getElementById('status');
const state = { paused: false, previous: null, time: 0, speed: 1 };
const cards = data.clips.map(clip => {
  const article = document.createElement('article');
  const title = document.createElement('h2');
  title.textContent = clip.label;
  const stage = document.createElement('div');
  stage.className = 'stage';
  const canvas = document.createElement('canvas');
  [canvas.width, canvas.height] = [144, 120];
  stage.append(canvas);
  const output = document.createElement('output');
  article.append(title, stage, output);
  document.getElementById('cards').append(article);
  return { clip, canvas, context: canvas.getContext('2d'), output };
});

function resize() {
  const zoom = Number(document.getElementById('zoom').value);
  for (const card of cards) {
    card.canvas.style.width = `${card.canvas.width * zoom}px`;
    card.canvas.style.height = `${card.canvas.height * zoom}px`;
  }
}

function loadImage(spec) {
  return new Promise((resolve, reject) => {
    const image = new Image();
    image.onload = () => {
      if (image.naturalWidth !== spec.width || image.naturalHeight !== spec.height) {
        reject(new Error(`${spec.image}: 이미지 크기와 메타데이터가 다릅니다.`));
      } else {
        resolve(image);
      }
    };
    image.onerror = () => reject(new Error(`${spec.image}: 이미지를 읽을 수 없습니다.`));
    image.src = spec.image;
  });
}

// Cache only sampling/alpha normalization. Never mirror limbs, replace a pose,
// interpolate anatomy, or reuse one half-cycle as the other half-cycle.
function makeFrame(image, spec, frame) {
  const canvas = document.createElement('canvas');
  [canvas.width, canvas.height] = data.previewCell;
  const context = canvas.getContext('2d');
  context.imageSmoothingEnabled = false;
  const [x, y, width, height] = frame.rect;
  const scale = spec.previewScale;
  const anchor = frame.root;
  context.drawImage(image, x, y, width, height,
    Math.round(data.previewRoot[0] - anchor[0] * scale),
    Math.round(data.previewRoot[1] - anchor[1] * scale),
    Math.round(width * scale), Math.round(height * scale));
  const pixels = context.getImageData(0, 0, canvas.width, canvas.height);
  for (let offset = 3; offset < pixels.data.length; offset += 4) {
    pixels.data[offset] = pixels.data[offset] > spec.alphaCutoff ? 255 : 0;
  }
  context.putImageData(pixels, 0, 0);
  return canvas;
}

function render() {
  for (const card of cards) {
    const index = card.manualIndex ?? Math.floor(state.time * card.clip.fps) % card.frames.length;
    card.index = index;
    const context = card.context;
    context.imageSmoothingEnabled = false;
    context.fillStyle = '#3a4048';
    context.fillRect(0, 0, card.canvas.width, card.canvas.height);
    const origin = [Math.round(card.canvas.width / 2 - data.previewRoot[0]),
                    card.canvas.height - 12 - data.previewRoot[1]];
    context.fillStyle = '#30353d';
    context.fillRect(0, card.canvas.height - 11, card.canvas.width, 1);
    context.drawImage(card.frames[index], ...origin);
    card.output.textContent = `프레임 ${index + 1}/${card.frames.length} · ${(card.clip.fps * state.speed).toFixed(1)} FPS`;
  }
}

document.getElementById('pause').onclick = event => {
  state.paused = !state.paused;
  if (!state.paused) cards.forEach(card => { card.manualIndex = null; });
  event.target.textContent = state.paused ? '재생' : '일시 정지';
};

document.getElementById('step').onclick = () => {
  state.paused = true;
  cards.forEach(card => { card.manualIndex = ((card.index ?? 0) + 1) % card.frames.length; });
  document.getElementById('pause').textContent = '재생';
  render();
};

document.getElementById('zoom').onchange = resize;
document.getElementById('speed').oninput = event => {
  state.speed = Number(event.target.value);
  document.getElementById('speed-value').textContent = `${state.speed}배`;
};
resize();

Promise.all(data.clips.map(async (clip, index) => {
  const image = await loadImage(clip.source);
  cards[index].frames = clip.frames.map(frame => makeFrame(image, clip.source, frame));
})).then(() => {
  const movement = cards.find(card => card.clip.name === 'move');
  const sheet = document.getElementById('move-sheet');
  [sheet.width, sheet.height] = [data.previewCell[0] * 4, data.previewCell[1] * 2];
  sheet.style.width = `${sheet.width * 3}px`;
  const context = sheet.getContext('2d');
  context.imageSmoothingEnabled = false;
  movement.frames.forEach((frame, index) => {
    context.drawImage(frame, (index % 4) * data.previewCell[0],
      Math.floor(index / 4) * data.previewCell[1]);
  });
  status.textContent = '대기 4프레임 / 이동 8프레임 · 원본 포즈 재생 · 게임 연결 전 검토용';
  function tick(timestamp) {
    if (state.previous !== null && !state.paused) {
      state.time += Math.min((timestamp - state.previous) / 1000, 0.1) * state.speed;
    }
    state.previous = timestamp;
    render();
    requestAnimationFrame(tick);
  }
  requestAnimationFrame(tick);
}).catch(error => {
  status.textContent = `${error.message} — 로컬 이미지 보안 제한이 있다면 README의 서버로 미리보기를 여세요.`;
});
