// The AWS mode's look: one class on <body> that the stylesheet hangs everything on.
// Remembered per session, so a reload shows the mode before the first frame arrives.
const KEY = 'caw.aws.';

export function applyAwsMode(code, frame) {
  let on = false;
  try {
    if (frame) sessionStorage.setItem(KEY + code, frame.awsMode ? '1' : '');
    on = frame ? !!frame.awsMode : sessionStorage.getItem(KEY + code) === '1';
  } catch {
    on = !!frame?.awsMode;  // private mode without storage
  }
  document.body.classList.toggle('aws-mode', on);
  // A page cached from before the AWS look has no brand; it must still connect.
  const brand = document.getElementById('aws-brand');
  if (brand) brand.hidden = !on;
  return on;
}

export function isAwsMode() {
  return document.body.classList.contains('aws-mode');
}
