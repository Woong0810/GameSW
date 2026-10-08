'use strict';

const data = window.PLAYER_SPRITE;
const state = { paused: false, time: 0, previous: null, speed: 1, weapon: true };
const status = document.getElementById('status');
const cards = data.clips.map(clip => {
  const article = document.createElement('article');
  const title = document.createElement('h2');
  title.textContent = clip.label;
  const stage = document.createElement('div');
  stage.className = 'stage';
  const canvas = document.createElement('canvas');
  canvas.width = 120;
  canvas.height = 96;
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
        reject(new Error(`${spec.image}: 원본 크기가 메타데이터와 다릅니다.`));
        return;
      }
      resolve(image);
    };
    image.onerror = () => reject(new Error(`${spec.image}: 이미지를 읽을 수 없습니다.`));
    image.src = spec.image;
  });
}

// Apply the same binary alpha test used for cutout sprites, without changing
// the source PNGs. Integer-sized display canvases preserve square pixels.
function cutout(image, rect, width, height, cutoff) {
  const canvas = document.createElement('canvas');
  canvas.width = width;
  canvas.height = height;
  const context = canvas.getContext('2d');
  context.imageSmoothingEnabled = false;
  context.drawImage(image, ...rect, 0, 0, width, height);
  try {
    const pixels = context.getImageData(0, 0, width, height);
    for (let offset = 3; offset < pixels.data.length; offset += 4) {
      pixels.data[offset] = pixels.data[offset] > cutoff ? 255 : 0;
    }
    context.putImageData(pixels, 0, 0);
  } catch (error) {
    // Some browsers restrict pixel reads from file:// images. Still render the
    // original alpha; localhost preview allows the complete cutout behavior.
    status.textContent = '로컬 파일 보안으로 원본 알파 표시 중. README의 localhost 실행 방법으로 알파 컷오프를 확인할 수 있습니다.';
  }
  return canvas;
}

function buildFrames(body) {
  const scale = data.body.previewCell / data.body.cell[0];
  for (const card of cards) {
    card.frames = card.clip.frames.map(frame => {
      const source = cutout(body, frame.rect,
        data.body.previewCell, data.body.previewCell, data.body.alphaCutoff);
      if (!frame.mirrorLower) return source;

      const canvas = document.createElement('canvas');
      canvas.width = canvas.height = data.body.previewCell;
      const context = canvas.getContext('2d');
      context.imageSmoothingEnabled = false;
      context.drawImage(source, 0, 0);
      const path = new Path2D();
      data.body.lowerMirrorPolygon.forEach(([x, y], index) => {
        if (index === 0) path.moveTo(x * scale, y * scale);
        else path.lineTo(x * scale, y * scale);
      });
      path.closePath();
      // Rejected masking experiment: does not establish a correct gait cycle.
      // Retained only for comparison with the replacement v005 sprite poses.
      context.globalCompositeOperation = 'destination-out';
      context.fill(path);
      context.globalCompositeOperation = 'source-over';
      context.save();
      context.clip(path);
      context.translate(2 * data.body.lowerMirrorAxis * scale, 0);
      context.scale(-1, 1);
      context.drawImage(source, 0, 0);
      context.restore();
      return canvas;
    });
  }
  const atlas = document.getElementById('export-atlas');
  const context = atlas.getContext('2d');
  context.imageSmoothingEnabled = false;
  cards.forEach((card, row) => card.frames.forEach((frame, column) => {
    context.drawImage(frame, column * 64, row * 64);
  }));
}

function render(axe) {
  const scale = data.body.previewCell / data.body.cell[0];
  const axeScale = data.axe.previewHeight / data.axe.rect[3];
  const root = [80, 82];
  for (const card of cards) {
    const index = card.manualIndex ?? Math.floor(state.time * card.clip.fps) % card.frames.length;
    card.index = index;
    const frame = card.clip.frames[index];
    const frameRoot = frame.root ?? data.body.root;
    const origin = [root[0] - frameRoot[0] * scale,
                    root[1] - frameRoot[1] * scale];
    const context = card.context;
    context.imageSmoothingEnabled = false;
    context.fillStyle = '#3a4048';
    context.fillRect(0, 0, card.canvas.width, card.canvas.height);
    context.fillStyle = '#30353d';
    context.fillRect(0, root[1] + 1, card.canvas.width, 1);

    if (state.weapon) {
      context.save();
      context.translate(Math.round(origin[0] + frame.hand[0] * scale),
                        Math.round(origin[1] + frame.hand[1] * scale));
      context.rotate(frame.angle * Math.PI / 180);
      context.drawImage(axe, -data.axe.grip[0] * axeScale,
                        -data.axe.grip[1] * axeScale);
      context.restore();
    }
    // Hand/body overdraw covers the shaft where the closed fist grips it.
    context.drawImage(card.frames[index], Math.round(origin[0]), Math.round(origin[1]));
    const lead = frame.lead ? ` · ${frame.lead === 'left' ? '왼발' : '오른발'} ${frame.passing ? '지지' : '전진'}` : '';
    card.output.textContent = `프레임 ${index + 1}/4 · ${(card.clip.fps * state.speed).toFixed(1)} FPS${lead}`;
  }
}

document.getElementById('pause').onclick = event => {
  state.paused = !state.paused;
  if (!state.paused) {
    for (const card of cards) card.manualIndex = null;
  }
  event.target.textContent = state.paused ? '재생' : '일시 정지';
};
document.getElementById('step').onclick = () => {
  state.paused = true;
  for (const card of cards) card.manualIndex = ((card.index ?? 0) + 1) % card.frames.length;
  document.getElementById('pause').textContent = '재생';
};
document.getElementById('weapon').onchange = event => { state.weapon = event.target.checked; };
document.getElementById('zoom').onchange = resize;
document.getElementById('speed').oninput = event => {
  state.speed = Number(event.target.value);
  document.getElementById('speed-value').textContent = `${state.speed}배`;
};
resize();

Promise.all([loadImage(data.body), loadImage(data.axe)]).then(([body, weapon]) => {
  status.textContent = '12프레임 · 몸/도끼 분리 · 64×64 셀에서 최근접 표시';
  buildFrames(body);
  const axeScale = data.axe.previewHeight / data.axe.rect[3];
  const axe = cutout(weapon, data.axe.rect,
                     Math.round(data.axe.rect[2] * axeScale), data.axe.previewHeight,
                     data.axe.alphaCutoff);
  function tick(timestamp) {
    if (state.previous !== null && !state.paused) {
      state.time += Math.min((timestamp - state.previous) / 1000, 0.1) * state.speed;
    }
    state.previous = timestamp;
    render(axe);
    requestAnimationFrame(tick);
  }
  requestAnimationFrame(tick);
}).catch(error => { status.textContent = error.message; });
