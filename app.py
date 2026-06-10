import numpy as np
import cv2
import tensorflow as tf
import serial
import time

# Arduino setup
arduino = serial.Serial(port='COM7', baudrate=9600, timeout=1)
time.sleep(2)  # Letx serial connection initialize

# Load model
interpreter = tf.lite.Interpreter(model_path="model.tflite")
interpreter.allocate_tensors()
input_details = interpreter.get_input_details()
output_details = interpreter.get_output_details()

# Load labels
with open("labels.txt", "r") as f:
    labels = [line.strip() for line in f.readlines()]

# Camera setup
cap = cv2.VideoCapture(0)

last_sent = None
last_send_time = 0

while True:
    ret, frame = cap.read()
    if not ret:
        continue

    frame = cv2.flip(frame, 1)
    resized = cv2.resize(frame, (224, 224))
    input_data = np.expand_dims(resized, axis=0).astype(np.uint8)

    # Predict
    interpreter.set_tensor(input_details[0]['index'], input_data)
    interpreter.invoke()
    output_data = interpreter.get_tensor(output_details[0]['index'])
    prediction = np.squeeze(output_data)

    class_id = int(np.argmax(prediction))
    confidence = int(prediction[class_id] * 100)
    label = labels[class_id]

    # Display
    cv2.putText(frame, f"{label}: {confidence}%", (10, 30),
                cv2.FONT_HERSHEY_SIMPLEX, 1, (0, 255, 0), 2)
    cv2.imshow("Result", frame)

    # Send class ID to Arduino if confident and not recently sent
    current_time = time.time()
    if confidence > 90:
        if class_id != last_sent or (current_time - last_send_time) > 3:
            print(f"Sending class ID: {class_id + 1}")
            arduino.write((str(class_id + 1) + '\n').encode())
            last_sent = class_id
            last_send_time = current_time

    if cv2.waitKey(1) & 0xFF == ord('q'):
        break

cap.release()
cv2.destroyAllWindows()